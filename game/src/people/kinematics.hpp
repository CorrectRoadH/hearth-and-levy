#pragma once
#include "body.hpp"

namespace battle {
// Solve elbows and knees in a bend plane. The hand/foot path is continuous at full reach.
inline V bend(V from, V end, V pole, float length) {
  V delta = end - from, dir = delta.unit();
  return from + delta * .5f +
         (pole - dir * dir.dot(pole)).unit() *
             std::sqrt(std::max(.00002f, length * length - delta.dot(delta) * .25f));
}
inline Basis limb(V a, V b, float length) {
  // Transport local X by the shortest rotation from the relaxed limb.
  // Switching cross-product references at horizontal used to flip the armour.
  V y=(a-b).unit();
  const V neutral={0,.8660254f,-.5f};
  float denom=1+neutral.dot(y);
  V x=denom>.00001f?(V{1,0,0}-(neutral+y)*(y.x/denom)).unit():V{1,0,0};
  V z=x.cross(y).unit();
  return {y.cross(z), (a-b)*(1/length), z, a};
}
} // namespace battle
