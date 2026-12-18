#pragma once
#include "rts/actors.hpp"
#include "rts/app.hpp"
#include "ui/canvas.hpp"
namespace battle::rts {
class MotionPlayer {
public:
  MotionPlayer(std::string_view clip, bool paused, double time);
  void input(const Input &);
  iso_crowd sample(Actors &, Screen &, iso_frame &, double dt);
  iso_overlay draw(const Screen &);
  bool hud = true;
  float zoom = 0;

private:
  int selected = 0, rate = 2, last = -61, turn = 0;
  double cursor = 0;
  bool paused = false, depth = false;
  Motion poses[2];
  Canvas canvas;
  Point mouse{};
  Box track{};
  std::vector<std::pair<Box, WPARAM>> buttons;
};
void review(iso_engine *, Actors &, iso_frame &, Screen &, const std::filesystem::path &,bool fallsOnly);
} // namespace battle::rts
