#pragma once
#include "world.hpp"

namespace battle::rts {
// Keep local rendering and network publication in agreement. Remembered
// ground is not a live report of shots, lodged arrows or casualties.
struct CombatVisibility {
  const World &world;
  int viewer;

  bool observed(Point p) const { return viewer < 0 || !world.config.fog || world.sight[viewer].at(p) == 2; }
  bool visible(const Missile &m) const {
    // A directly aimed shot may leave its owner's view. Other trajectories
    // must disclose neither a hidden shooter nor a hidden intended target.
    return observed(m.a) && (observed(m.b) || (m.draw > 0 && viewer == m.owner));
  }
  bool visible(const EmbeddedArrow &a) const {
    return world.tick - a.tick <= EmbeddedArrow::life && observed(a.p) &&
           (!a.surface || (world.valid(a.surface) && observed(world.objects[a.surface].p)));
  }
  bool visible(const Effect &fx) const {
    return (fx.type == Effect::Fatal || fx.type == Effect::Wound || fx.type == Effect::Parry) &&
           observed(fx.p);
  }
};
} // namespace battle::rts
