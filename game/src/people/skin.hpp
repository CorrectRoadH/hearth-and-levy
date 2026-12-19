#pragma once
#include "assets.hpp"

namespace battle::people {
// The grip and arm share one continuous surface. Host state only
// determines the pose. These short-lived vertices belong to the camera.
class WristSkin {
public:
  explicit WristSkin(const Assets &);
  void begin() { posed.clear(); }
  void bend(Basis palm, Basis forearm, Basis upper, bool slender);
  const iso_deformed_mesh *mesh();

private:
  struct Rest {
    V p[2], n[2];
    float weight, slope;
    uint32_t source;
    bool elbow;
  };
  std::vector<Rest> rest;
  std::vector<uint32_t> triangles;
  std::vector<iso_deformed_vertex> posed;
  iso_deformed_mesh view{};
};
} // namespace battle::people
