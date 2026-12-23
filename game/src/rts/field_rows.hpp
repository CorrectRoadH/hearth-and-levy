#pragma once
#include "world.hpp"

namespace battle::rts {
// Express work stations in plot space. An angled field's crops, sowing
// route and harvest row must turn with the fence and the shed.
struct FieldRows {
  static constexpr int count=6;
  static constexpr float spacing=.523f, first=1.34f;
  Point origin,front;
  explicit FieldRows(const Object& field)
      : origin(field.p),front{steady::sin(field.angle),steady::cos(field.angle)} {}
  Point at(float x,float z)const{return origin+right(front)*x+front*z;}
  static float row(int index){return first-spacing*index;}
};
} // namespace battle::rts
