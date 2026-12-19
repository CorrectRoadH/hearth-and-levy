#pragma once
#include "rts/actors.hpp"

namespace battle::rts {
// Reuse the actors' immutable geometry buffer and submit additional static
// parts. Construction progress and visibility always come from the world.
class Architecture {
 public:
  static const Assets& assets(const Actors& scene){return scene.art;}
  static Kind model(std::string_view);
  static void draw(Actors&,const World&,int local,const Screen&,float alpha=1.f);
};
} // namespace battle::rts
