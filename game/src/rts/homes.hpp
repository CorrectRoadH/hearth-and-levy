#pragma once
#include "world.hpp"

namespace battle::rts {
// Local X is across the facade. Local +Z points down the steps.
// Keep the thresholds paired with the Blender floor plans in settlement/.
inline Point homeDoor(const Object& b,Faction faction){
  constexpr Point offsets[][3]={
    {{-.675f,1.322f},{.696f,1.339f},{0,1.339f}},
    {{-.153f,.531f},{.706f,1.424f},{-.689f,1.424f}},
    {{-.656f,.531f},{.624f,1.424f},{-.613f,1.424f}},
    {{-1.214f,1.49f},{0,1.489f},{1.164f,1.489f}},
    {{0,1.9f},{-1.264f,1.884f},{1.188f,1.884f}}
  };
  int row=b.kind==Kind::Hall?3:b.kind==Kind::Manor?4:architectureStyle(faction);
  auto d=offsets[row][b.housePlan];
  Point forward{steady::sin(b.angle),steady::cos(b.angle)};
  return b.p+Point{forward.z,-forward.x}*d.x+forward*d.z;
}
} // namespace battle::rts
