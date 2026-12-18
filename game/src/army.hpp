#pragma once
#include "battle.hpp"
#include "people/armour.hpp"
#include "people/animation.hpp"
namespace battle {
class Army {
 public:
  Army();
  unsigned samples = 0;
  iso_crowd pose(const Battle& sim, const iso_camera& camera, int width, int height);

 private:
  std::array<Mesh, 3> models;
  std::vector<int> visible;
  std::vector<iso_crowd_instance> poses;
  std::vector<iso_crowd_piece> pieces;
};
}  // namespace battle
