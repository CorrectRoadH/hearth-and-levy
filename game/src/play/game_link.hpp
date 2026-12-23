#pragma once
#include "platform/endpoint.hpp"
#include <chrono>
#include <iso/iso.h>

namespace battle::rts {
class Council;
// Opt-in transport to a local MCP process. The window thread only consumes
// a request at a rendered frame.
class GameLink {
 public:
  explicit GameLink(bool enabled){if(enabled)endpoint=std::make_unique<platform::Endpoint>();}
  void poll(Council& council,iso_engine* engine){
    if(endpoint)endpoint->poll([&](std::string request){
      heard=std::chrono::steady_clock::now();
      return answer(council,engine,std::move(request));
    });
  }
  auto silence()const{return std::chrono::steady_clock::now()-heard;}
 private:
  std::chrono::steady_clock::time_point heard=std::chrono::steady_clock::now();
  std::unique_ptr<platform::Endpoint> endpoint;
  static std::vector<uint8_t> answer(Council&,iso_engine*,std::string request);
};
} // namespace battle::rts
