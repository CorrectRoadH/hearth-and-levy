#include "endpoint.hpp"
#include <windows.h>
#include <sddl.h>
#include <array>
#include <format>
#include <stdexcept>

namespace battle::platform {
struct Endpoint::State {
  enum class Step { Connect, Read, Write, Close } step = Step::Connect;
  HANDLE pipe = INVALID_HANDLE_VALUE;
  OVERLAPPED io{};
  bool pending = false;
  std::array<char, requestLimit> request{};
  std::vector<uint8_t> response;

  void reset() {
    DisconnectNamedPipe(pipe);
    pending = false;
    step = Step::Connect;
  }
  ~State() {
    if (pipe == INVALID_HANDLE_VALUE)
      return;
    if (pending) {
      CancelIoEx(pipe, &io);
      DWORD bytes;
      GetOverlappedResult(pipe, &io, &bytes, TRUE);
    }
    CloseHandle(pipe);
    if (io.hEvent)
      CloseHandle(io.hEvent);
  }
};
Endpoint::Endpoint() : state(std::make_unique<State>()) {
  // Give the pipe's owner exclusive access and refuse remote pipe clients.
  PSECURITY_DESCRIPTOR acl{};
  if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;GA;;;OW)", SDDL_REVISION_1, &acl, nullptr))
    throw std::runtime_error("Cannot secure the local game controller.");
  SECURITY_ATTRIBUTES access{sizeof(SECURITY_ATTRIBUTES), acl, FALSE};
  const auto path = std::format(LR"(\\.\pipe\hearth-and-levy-{})", GetCurrentProcessId());
  auto& s = *state;
  s.pipe = CreateNamedPipeW(path.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_REJECT_REMOTE_CLIENTS, 1, 65536,
                            DWORD(s.request.size()), 0, &access);
  LocalFree(acl);
  if (s.pipe == INVALID_HANDLE_VALUE)
    throw std::runtime_error("Cannot open the local game controller.");
  s.io.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!s.io.hEvent)
    throw std::runtime_error("Cannot create the local game event.");
}
Endpoint::~Endpoint() = default;
void Endpoint::poll(const Answer& answer) {
  using Step = State::Step;
  auto& s = *state;
  for (int transition = 0; transition < 5; transition++) {
    DWORD bytes = 0;
    if (s.pending) {
      if (!GetOverlappedResult(s.pipe, &s.io, &bytes, FALSE)) {
        if (GetLastError() == ERROR_IO_INCOMPLETE)
          return;
        s.reset();
        return;
      }
      s.pending = false;
    } else {
      ResetEvent(s.io.hEvent);
      BOOL ready = FALSE;
      switch (s.step) {
        case Step::Connect:
          ready = ConnectNamedPipe(s.pipe, &s.io);
          if (!ready && GetLastError() == ERROR_PIPE_CONNECTED)
            ready = TRUE;
          break;
        case Step::Read:
        case Step::Close:
          ready = ReadFile(s.pipe, s.request.data(), DWORD(s.request.size()), &bytes, &s.io);
          break;
        case Step::Write:
          ready = WriteFile(s.pipe, s.response.data(), DWORD(s.response.size()), &bytes, &s.io);
          break;
      }
      if (!ready) {
        if (GetLastError() == ERROR_IO_PENDING)
          s.pending = true;
        else
          s.reset();
        return;
      }
    }
    switch (s.step) {
      case Step::Connect:
        s.step = Step::Read;
        break;
      case Step::Read:
        s.response = answer({s.request.data(), bytes});
        s.step = Step::Write;
        break;
      case Step::Write:
        if (bytes != s.response.size()) {
          s.reset();
          return;
        }
        // The reader acknowledges receipt before the pipe disconnects.
        // Never FlushFileBuffers() on the render thread.
        s.step = Step::Close;
        break;
      case Step::Close:
        s.reset();
        return;
    }
  }
}
}  // namespace battle::platform
