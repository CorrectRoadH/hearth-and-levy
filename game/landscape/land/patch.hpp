// One chunk of land, worked out once and then read many times. The formulas of map.hpp are sampled
// on a grid shared by all chunks, so neighbours agree along their border.
#pragma once
#include <iso/iso.h>

#include <memory>

#include "land/map.hpp"

namespace game {

inline constexpr double chunk_metres = ISO_CHUNK_METRES;

class Patch {
 public:
  Patch(int i, int j);

  double heightAt(double x, double z) const;
  // What map.hpp says about a spot in this chunk.
  Spot spotAt(double x, double z) const;
  // The texels of the terrain: heights of ground and water, and two images with four soils each.
  void paint(std::vector<float>& heights, std::vector<uint8_t>& soil) const;

  const Spot2 corner;
  std::vector<size_t> regions;  // that touch it

 private:
  static constexpr int nodes = ISO_CHUNK_METRES + 4;  // heights, one per metre, from one metre before the chunk on
  static constexpr int broad = 2;                     // metres between samples of everything that changes slowly
  static constexpr int broad_nodes = ISO_CHUNK_METRES / broad + 1;
  using Broad = std::array<float, size_t(broad_nodes) * broad_nodes>;

  double slopeAt(int column, int row) const;

  std::array<float, size_t(nodes) * nodes> heights_;
  Broad edge_, sea_, road_, open_, slope_, level_;
  std::vector<Broad> weights_;  // of the regions above
};

}  // namespace game
