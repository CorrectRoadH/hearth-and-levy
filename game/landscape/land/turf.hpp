// The grasses of the map and where each of them grows.
//
// A sward is never one grass. Each species has its own green, its own flower heads and its own idea of a
// good spot: sheep's fescue stays fine and grey on dry banks, Yorkshire fog turns whole patches soft and
// pinkish, hair-grass and sedge sit in the damp hollows. Plants spread from their roots, so they stand
// in patches a few metres wide that run into each other.
#pragma once
#include "land/map.hpp"

namespace game {

struct Grass {
  std::string species;
  double likes;  // how damp it likes the ground, from 0 on a dry bank to 1 in a wet hollow
  double share;  // how much of it there is
};
struct Sward {
  std::string name;
  std::vector<Grass> grasses;
};

const Sward& swardNamed(std::string_view name);

// How damp a spot is: low along the water and in the shade, drained where it slopes.
double dampnessAt(const Spot& spot);

// The grass that has won a spot. `luck` from 0 to 1 decides where several would do.
const std::string& grassAt(const Sward& sward, const Spot& spot, double damp, double luck);

inline constexpr const char* trodden = "trodden";  // what is left along a path

}  // namespace game
