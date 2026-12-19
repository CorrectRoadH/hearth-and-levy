#pragma once
#include "community.hpp"
#include "rts/wire.hpp"

namespace battle::rts {
void writeStyle(wire::Writer&,const people::Style&);
people::Style readStyle(wire::Reader&);
void writeLedger(wire::Writer&,const TownView&);
void readLedger(wire::Reader&,TownView&,int tick,int limit,const SkillRules&);
wire::Writer snapshot(const World &, const TownView &, int player);
void receiveView(wire::Reader &, World &, TownView &, int player);

// TCP preserves frame order. Reassemble a whole simulation tick before
// exposing any of its new objects, orders or effects to the renderer.
constexpr size_t viewLimit = 480 * 1024;
constexpr size_t fragmentPayload = wire::frameLimit - 6; // Protocol, type and final bit.
template <class Send> void sendView(const wire::Bytes &view, Send send) {
  if (view.size() <= wire::frameLimit) {
    send(view);
    return;
  }
  for (size_t off = 0; off < view.size(); off += fragmentPayload) {
    size_t end = std::min(off + fragmentPayload, view.size());
    wire::Writer frame(wire::Message::Fragment);
    frame.byte(end == view.size());
    frame.data.insert(frame.data.end(), view.begin() + off, view.begin() + end);
    send(frame.data);
  }
}
bool receiveViewFrame(wire::Reader &, wire::Bytes &pending, World &, TownView &, int player);
} // namespace battle::rts
