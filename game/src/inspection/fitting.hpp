#pragma once
#include "ui/canvas.hpp"
#include "people/character.hpp"
#include "rts/app.hpp"

namespace battle::rts {
// Local inspection controls. No inventory or network state is written here.
struct Fitting {
  int row=-1,outfit=-1;
  bool hud=true,moving=false;
  float heading=0,zoom=0,phaseOverride=-1;
  Strike strike=Strike::right;
  people::Loadout current;
  people::Person models[2]{
    {people::Body::Male,people::Hair::Cropped,people::Beard::Short,.51f,1},
    {people::Body::Female,people::Hair::Tied,people::Beard::None,.51f,.947f}};
  static people::Loadout preset(int index);
  void select(int index);
  void input(const Input&);
  void camera(Screen& screen)const;
  iso_crowd lineup(class Actors&,float time)const;
  iso_overlay draw(const Screen&);
 private:
  enum class Control { Preset, Row, Turn, Move, Reset, Hat, Shirt, Coat, Belt, Cloak, Gloves, Legs,
    Boots, Weapon, Shield, Hair, Beard, Hide };
  struct Hit {Box rect; Control control; int value;};
  std::vector<Hit> buttons;
  Canvas canvas;
  Point mouse;
  void activate(Control,int value);
};
} // namespace battle::rts
