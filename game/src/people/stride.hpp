#pragma once
#include "motion.hpp"
#include "body.hpp"

namespace battle::people {
// Body-local metres. All angles in radians. Right limbs sample the
// mirrored opposite half of the original RPG's cycle.
struct StridePose {
  float shift=0, lift=0, pelvis=0, rock=0, twist=0, lean=0, bank=0;
  V ankle[2]{}, hand[2]{}, elbow[2]{};
  float pitch[2]{};
};
constexpr float walkLength=1.36f, runLength=4.6f*40/60;
StridePose stridePose(const Stride& state,bool female);
} // namespace battle::people
