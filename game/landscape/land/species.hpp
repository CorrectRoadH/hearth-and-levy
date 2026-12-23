// What grows and lies on the map, and the recipes that TreeGen makes it from.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace game {

enum class Kind { tree, plant, grass };
enum class Resource { none, tree, bush, rock };  // what someone can harvest from it

// What is asked of TreeGen. Zero and empty mean: as usual for the species.
struct Recipe {
  std::string species;  // or the preset of a grass
  double seed = 1;
  double height = 0, width = 0, depth = 0;  // metres. Those of rocks other than the height are shares of it
  std::string habit;
  double autumn = 0;
  std::string leaf, green, tips;  // colours such as #5f7d35
  double lichen = 0;
  double density = 0, bend = 0, patchiness = 0, dryness = 0;  // of grasses
};

struct Species {
  std::string name;
  Kind kind = Kind::plant;
  Resource resource = Resource::none;
  Recipe recipe;
  double spacing = 0;             // the clear width each one needs at full size
  std::array<double, 2> scale{};  // the range of sizes
  double trunk = 0;               // radius in metres that nobody can walk through, at full size
  double sink = 0;                // how deep it is set into the ground
  bool floats = false;            // lies on the water
  bool light = false;  // too low for anyone to miss its shadow, so rays pass through it
};

extern const std::vector<Species> all_species;
uint32_t speciesNamed(std::string_view name);

}  // namespace game
