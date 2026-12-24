#include "system.hpp"
#include "wide.hpp"
#include <dbghelp.h>
#include <fcntl.h>
#include <io.h>
#include <shellapi.h>
#include <shlobj.h>
#include <cstdio>
#include <format>

namespace battle::platform {
namespace {
std::filesystem::path reports;

LONG WINAPI crashed(EXCEPTION_POINTERS* failure) {
  // Another fault inside of this function must not start it again.
  SetUnhandledExceptionFilter(nullptr);
  SYSTEMTIME now;
  GetLocalTime(&now);
  const auto file = reports / std::format("crash-{:04}{:02}{:02}-{:02}{:02}{:02}.dmp", now.wYear, now.wMonth, now.wDay,
                                          now.wHour, now.wMinute, now.wSecond);
  bool written = false;
  const HMODULE library = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (const auto write = library ? reinterpret_cast<decltype(&MiniDumpWriteDump)>(
                                       reinterpret_cast<void*>(GetProcAddress(library, "MiniDumpWriteDump")))
                                 : nullptr) {
    const HANDLE out = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out != INVALID_HANDLE_VALUE) {
      MINIDUMP_EXCEPTION_INFORMATION about{GetCurrentThreadId(), failure, FALSE};
      written = write(GetCurrentProcess(), GetCurrentProcessId(), out, MiniDumpNormal, &about, nullptr, nullptr) != 0;
      CloseHandle(out);
    }
  }
  std::fprintf(stderr, "Crash 0x%08lx\n", failure->ExceptionRecord->ExceptionCode);
  std::fflush(nullptr);
  alert("Hearth & Levy", written ? std::format("The game has stopped because of an unexpected problem.\n\nA report was saved as\n{}\n\n"
                                               "It stays on this computer unless you share it.",
                                               narrow(file.native()))
                                 : "The game has stopped because of an unexpected problem.");
  return EXCEPTION_EXECUTE_HANDLER;
}
bool redirected(DWORD stream) {
  const HANDLE handle = GetStdHandle(stream);
  return handle && handle != INVALID_HANDLE_VALUE && GetFileType(handle) != FILE_TYPE_UNKNOWN;
}
}  // namespace

std::filesystem::path installDirectory() {
  static const auto folder = [] {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), DWORD(path.size())));
    return std::filesystem::path(path).parent_path();
  }();
  return folder;
}
std::filesystem::path userDirectory() {
  wchar_t* found = nullptr;
  std::filesystem::path folder;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &found)))
    folder = std::filesystem::path(found) / "HearthAndLevy";
  CoTaskMemFree(found);
  return folder;
}
int processId() { return int(GetCurrentProcessId()); }
void binaryOutput() { _setmode(_fileno(stdout), _O_BINARY); }
void joinConsole() {
  const bool out = redirected(STD_OUTPUT_HANDLE), err = redirected(STD_ERROR_HANDLE);
  if ((out && err) || !AttachConsole(ATTACH_PARENT_PROCESS))
    return;
  FILE* stream = nullptr;
  if (!out)
    freopen_s(&stream, "CONOUT$", "w", stdout);
  if (!err)
    freopen_s(&stream, "CONOUT$", "w", stderr);
}
void catchCrashes(std::filesystem::path folder) {
  reports = std::move(folder);
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  SetUnhandledExceptionFilter(crashed);
}
void alert(std::string_view title, std::string_view text) {
  MessageBoxW(nullptr, wide(text).c_str(), wide(title).c_str(), MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
}
bool reveal(const std::filesystem::path& folder) {
  return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"explore", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}
void rest(double seconds) {
  // The flag asks for a timer of half a millisecond. Windows 10 knows it since 2018.
  static const HANDLE timer = [] {
    constexpr DWORD exact = 2, access = TIMER_MODIFY_STATE | SYNCHRONIZE;
    const HANDLE fine = CreateWaitableTimerExW(nullptr, nullptr, exact, access);
    return fine ? fine : CreateWaitableTimerExW(nullptr, nullptr, 0, access);
  }();
  LARGE_INTEGER due{};
  due.QuadPart = -LONGLONG(seconds * 1e7);
  if (due.QuadPart < 0 && timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
    WaitForSingleObject(timer, DWORD(seconds * 1000) + 20);
}
std::string language() {
  // What the menus of Windows speak, not the place whose formats it uses.
  ULONG count = 0, size = 0;
  if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size) || !size)
    return {};
  std::wstring list(size, L'\0');
  if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, list.data(), &size))
    return {};
  return narrow(list.c_str());  // the first of several
}
std::string systemName() {
  // The documented calls report the version named in the manifest instead.
  using Version = LONG(WINAPI*)(OSVERSIONINFOW*);
  OSVERSIONINFOW info{sizeof(OSVERSIONINFOW)};
  const HMODULE library = GetModuleHandleW(L"ntdll.dll");
  if (const auto read = library ? reinterpret_cast<Version>(reinterpret_cast<void*>(GetProcAddress(library, "RtlGetVersion")))
                                : nullptr)
    read(&info);
  return std::format("Windows {} (build {})", info.dwBuildNumber >= 22000 ? 11 : int(info.dwMajorVersion), info.dwBuildNumber);
}
}  // namespace battle::platform
