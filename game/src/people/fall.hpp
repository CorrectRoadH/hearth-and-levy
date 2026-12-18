#pragma once
#include "body.hpp"
#include "motion.hpp"

namespace battle::people {
// Analytic in time so a late observer and a rewound review frame agree.
V groundBend(V a, V b, V joint, float floor, float side);
Basis dropGear(Basis held, V impulse, bool shield, float time, float heading);
struct FallPose {
  float t = 0, side = 0, turn = 0, weight = 0, spine = 0, slide = 0, tilt = 0, twist = 0, spread = 0;
  bool forward = false, leg = false;
  FallPose(const Motion &pose, float time, float facing, int id);
  V pelvis(V initial) const;
  Basis trunk(V hips, float initialYaw, float lean, float bank, bool upper) const;
  Basis head(Basis chest, Basis initial) const;
  V ankle(int k, V foot, V hip) const;
  V palm(int k, V hand, V shoulder) const;
  Basis gear(int k, Basis held, V hand) const;
};
} // namespace battle::people
