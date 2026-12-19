#pragma once
#include "animation.hpp"
#include "body.hpp"

namespace battle::people {
// Eye, gaze and presentation weights only. The controller supplies no mesh
// IDs and has no access to garment fitting or anatomical attachment offsets.
struct ViewArms {
  Basis eye;
  float brace = 0, dash = 0, bash = 0, recoil = 0;
  Point sway{};
  class WristSkin *skin = nullptr;
};
// Local grip axis +Y runs up the haft. +Z leads from wrist to knuckles.
// Positive X is the back of the left hand. The right mesh is reflected.
inline constexpr V gripWrist(int side) {
  return {side ? -.004f : .004f, -.025f, -.074f};
}
inline constexpr float forearmLength = .264f;
struct HandSockets {
  Basis hand[2]{};
  bool closed[2]{};
};
HandSockets animateArms(const Motion &, iso_crowd_instance &, const ViewArms &, float time, Grip,
                        Basis body);
} // namespace battle::people
