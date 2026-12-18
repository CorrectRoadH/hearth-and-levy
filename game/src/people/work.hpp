#pragma once
#include "animation.hpp"
#include "body.hpp"

namespace battle::people {
struct WorkPose {
  float pelvis=0, twist=0, drop=0, shift=0, lean=0, bank=0;
  float tilt=0,sweep=0,edge=-pi*.5f;
  V hands[2];
};
WorkPose workPose(Grip grip,float phase,float bounce,float stride,float run,float distance=1.25f);
} // namespace battle::people
