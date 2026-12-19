#pragma once
#include <windows.h>
#include <iso/iso.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace battle::rts {
class Council;
// Opt-in transport to a local MCP process. No network listener or worker
// thread. The window thread only consumes a request at a rendered frame.
class GameLink {
 public:
  explicit GameLink(bool enabled);
  ~GameLink();
  GameLink(const GameLink&)=delete;
  GameLink& operator=(const GameLink&)=delete;
  void poll(Council& council,iso_engine* engine);
 private:
  enum class State { Connect, Read, Write, Close } state=State::Connect;
  HANDLE pipe=INVALID_HANDLE_VALUE;
  OVERLAPPED io{};
  bool pending=false;
  std::array<char,4096> request{};
  std::vector<uint8_t> response;
  void reset();
  void process(Council&,iso_engine*,size_t bytes);
};
} // namespace battle::rts
