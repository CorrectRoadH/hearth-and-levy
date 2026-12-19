#pragma once
#include "animation.hpp"
#include "body.hpp"

namespace battle::people {
// Boat-local geometry in metres. A stroke is shared by both tholes and
// the seated character, so a change in speed cannot detach a palm.
struct Rowing {
  float sweep, depth, feather, lean, look;
  static constexpr V seat{0, .32f, .31f};
  static Rowing stroke(float phase, bool moving);
  Basis oar(int side) const;
  void animate(const Motion &, iso_crowd_instance &, Basis hull) const;
};
} // namespace battle::people
