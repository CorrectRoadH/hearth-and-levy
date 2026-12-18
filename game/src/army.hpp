#pragma once
#include "battle.hpp"
#include <iso/iso.h>
namespace battle {
struct Mesh {
  std::vector<iso_crowd_vertex> vertices;
  std::vector<uint32_t> indices;
};
enum class Grip { Sword, Spear, Bow, Tool, Cart };
Mesh armourMesh(int sides);
void animate(const Soldier& u, iso_crowd_instance& out, float alpha, float time, int id,
             Grip grip=Grip::Sword, bool kit=false);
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
