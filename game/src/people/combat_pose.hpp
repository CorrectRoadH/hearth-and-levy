#pragma once
#include "animation.hpp"
#include "body.hpp"

namespace battle::people {
struct WeaponPose {
  V hand;
  float tilt, sweep, edge;
};
WeaponPose swingPose(Strike strike, bool axe, float phase, float stride, float run, float breath, float style,
                     float bounce, bool checked);
struct DrawPose {
  V bow, nock;
  float open, anchor, release;
};
DrawPose drawPose(float phase, float bounce, float stride);
} // namespace battle::people
