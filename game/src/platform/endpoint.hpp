#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace battle::platform {
// A local, single client request channel for the owner of this process. It
// has no network listener and no thread. Every reply starts with its length.
class Endpoint {
 public:
  using Answer = std::function<std::vector<uint8_t>(std::string)>;
  Endpoint();
  ~Endpoint();
  Endpoint(const Endpoint&) = delete;
  Endpoint& operator=(const Endpoint&) = delete;
  // Handles at most one request and never waits for the client.
  void poll(const Answer& answer);
  static constexpr size_t requestLimit = 4096;

 private:
  struct State;
  std::unique_ptr<State> state;
};
}  // namespace battle::platform
