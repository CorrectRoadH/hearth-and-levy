#pragma once
#include "animation.hpp"
#include "body.hpp"

namespace battle::people {
struct WeaponPose {
  V hand;
  float tilt, sweep, edge;
};
WeaponPose swingPose(Strike strike, bool axe, float phase, float stride, float run, float breath, float style,
                     float bounce, bool checked, float highGuard = 0);
WeaponPose closeCut(WeaponPose key, Strike strike, bool axe, float phase, float room, bool checked);
struct DrawPose {
  V bow, nock;
  float open, anchor, release;
};
inline float bowOpen(float phase, float limit) {
  return ease(std::min(phase, limit) / .305f) * (1 - ease((phase - .736f) / .264f));
}
DrawPose drawPose(float phase, float bounce, float stride, float limit = 1);
} // namespace battle::people
