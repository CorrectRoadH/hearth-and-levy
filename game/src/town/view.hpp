#pragma once
#include "community.hpp"
#include "rts/wire.hpp"

namespace battle::rts {
// One byte covers a hand, one garment and an optional shield. The
// separate flags below the actor keep a rival's ammunition private.
inline constexpr Resource hands[]{Resource::Count,Resource::Sword,Resource::WarSpear,Resource::Bow,
                                  Resource::Stick,Resource::Pebble};
inline int armBits(const Arms& a) {
  int hand=int(std::ranges::find(hands,a.weapon)-std::begin(hands));
  int coat=a.coat==Resource::Count?0:1+int(a.coat)-int(Resource::HideCoat);
  return hand | (coat<<3) | (a.shield?64:0);
}
inline Arms readArms(int bits) {
  int hand=bits&7, coat=(bits>>3)&7;
  if(bits>127||hand>=int(std::size(hands))||coat>int(std::size(protection)))throw wire::Error{};
  Arms a{hands[hand],coat?protection[coat-1]:Resource::Count,(bits&64)!=0};
  if(!a.valid())throw wire::Error{};
  return a;
}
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
