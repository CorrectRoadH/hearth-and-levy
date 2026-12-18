// The regions of the map: what they look like and what grows there.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "land/noise.hpp"

namespace game {

// The soils that cover the land, in the order of the layers on the graphics card.
enum class Layer { meadow, litter, dirt, gravel, sand, mud, dry, alpine };
inline constexpr size_t layer_count = 8;

enum class Crop {
  none, wheat, barley, hay, rapeseed, ploughed, orchard, sunflowers, cabbages, lavender, olives, vines, fallow
};

// The kinds of spots that plants look for, see planter.cpp.
enum class Where { nowhere, wood, edge, open, anywhere, damp, crag, roadside, hedge, shallows, waterside, deep, beach, dune };

// How a plant spreads: one try for `each` so many square metres, or in `rows` so far apart and so far along.
// `patch` is the width of the patches that it keeps to, in metres.
struct Growth {
  std::string species;
  Where where = Where::nowhere;
  Crop crop = Crop::none;  // instead of the kind of spot, for what is sown in fields
  double each = 0, patch = 0;
  Spot2 rows{};
};

struct Region {
  std::string name, title;
  std::vector<Spot2> sites;  // the middles. Ground belongs to the nearest one. East is +x, south is +z
  double height = 0;         // the usual one above the sea
  double (*form)(double, double) = nullptr;   // the lie of the land, see landforms.hpp
  double open = 0;                            // the share of ground under open sky
  double (*woods)(double, double) = nullptr;  // how the trees spread over the rest, see openness.hpp
  double cover = 1;                           // thins out the turf
  std::vector<Crop> fields;
  std::vector<std::pair<Layer, double>> soil_open, soil_shaded;  // under open sky, and under trees
  std::string grass_open, grass_wood;  // the turf for both, or nothing where none grows
  std::vector<Growth> plants;
};

extern const std::vector<Region> regions;
size_t regionNamed(std::string_view name);

}  // namespace game
