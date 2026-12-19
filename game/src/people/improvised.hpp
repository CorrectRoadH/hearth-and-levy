#pragma once
#include "animation.hpp"
#include "body.hpp"

namespace battle::people {
inline constexpr bool improvised(Grip g) {
  return g == Grip::Fists || g == Grip::Stick || g == Grip::Throw;
}
// The same shoulder, release and recovery beats drive the public rig and
// the camera arms. Both sockets are measured at the centre of the palm.
struct ImprovisedPose {
  V palm[2], pole[2], hips;
  float roll[2]{}, tilt=0, sweep=0;
  float pelvis=0, twist=0, lean=0, bank=0;
};
ImprovisedPose improvisedPose(const Motion&,Grip,float phase,float guard,float dash,
                              float bounce,float stride,bool eye);
inline bool stoneInHand(const Motion& m) {
  return !m.loosedStone && (m.phase < contact || m.phase >= 1.f);
}
} // namespace battle::people
