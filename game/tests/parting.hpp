#pragma once
#include "rts/session.hpp"
#include <chrono>
#include <thread>

namespace battle::rts {
// A test host in a process of its own plays faster than real time, and its guest may be a few views
// behind when the match is decided. The guest leaves once it has seen the end.
inline void outlastGuest(Session &host) {
  const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(20);
  while (host.settings.slots[1].seat == Seat::Human && std::chrono::steady_clock::now() < limit) {
    host.update(0.);
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
}
} // namespace battle::rts
