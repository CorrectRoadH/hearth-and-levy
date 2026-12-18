// The design of the land, four kilometres on a side. Everything here is a formula of the position,
// so any spot can be worked out on its own.
#pragma once
#include <optional>

#include "land/regions.hpp"
#include "land/water.hpp"

namespace game {

inline constexpr double half_map = 2048;     // metres from the centre of the map to its edge
inline constexpr double field_turn = 0.35;   // radians, the direction of the rows in fields

// How strongly each region holds a spot. The weights add up to one.
struct Share {
  size_t region;
  double weight;
};
using Shares = std::vector<Share>;
Shares regionsAt(double x, double z);
double shareOf(const Shares& shares, size_t region);

struct Field {
  Crop crop;
  double border;  // metres to its edge
};

// Everything planting and painting need to know about a spot.
struct Spot {
  double x = 0, z = 0;
  double height = 0, level = 0;  // of the ground and of the nearest water
  double above = 0;              // the first over the second
  double slope = 0;              // rise per metre
  double edge = 0, sea = 0;      // metres to a lake, stream or sea, and to the beach
  double road = 0;
  double open = 0;  // from 0 under the trees to 1 in a clearing, at a named place and by the water
  Shares regions;
  std::optional<Field> field;
};

double heightAt(double x, double z);
Spot spotAt(double x, double z, double slope = 0);

// What grows in the field at a spot, if anybody farms there.
std::optional<Field> cropAt(double x, double z, const Shares& regions, double open);

// Weights of the soils at a spot. They add up to one.
std::array<double, layer_count> soilAt(const Spot& spot);

}  // namespace game
