#pragma once
#include <iso/iso.h>
#include <vector>
namespace battle {
struct Mesh {
  std::vector<iso_crowd_vertex> vertices;
  std::vector<uint32_t> indices;
};
Mesh armourMesh(int sides);
} // namespace battle
