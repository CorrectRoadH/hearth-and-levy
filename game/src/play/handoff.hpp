#pragma once
#include "hud.hpp"
#include "rts/world.hpp"

namespace battle::rts {
// Rendering state only. A switch never waits on this camera before it
// returns control to the player, and never advances the simulation.
class Handoff {
public:
  Screen frame(const World&, int viewer, const Screen& control, float alpha, float seconds);
  bool moving()const{return progress>0.f && progress<1.f;}
  void reset(){*this={};}
private:
  int actor=0;
  float progress=0, turn=0, clearance=0;
  iso_perspective gaze{};
};
} // namespace battle::rts
