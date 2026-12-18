// Decides what grows where. Every chunk is planted on its own and always in the same way, yet
// plants keep their distance across the borders: chunks take turns in a pattern of two by two, and
// each one makes room for the neighbours whose turn came before.
#pragma once
#include <map>

#include "land/patch.hpp"
#include "land/species.hpp"

namespace game {

struct Plant {
  uint32_t species;  // in all_species
  double x, y, z;
  double scale;
  int heading;  // 0 to 7
  double tint;
};

using Place2 = std::pair<int, int>;  // a chunk, counted from the middle of the map

// A chunk of land with all that stands on it.
struct Planted {
  std::unique_ptr<Patch> patch;
  std::vector<Plant> plants;
};

class Planter {
 public:
  // Plants all of these chunks and whatever they have to know of their neighbours, on all cores.
  void grow(const std::vector<Place2>& chunks);
  // Only for chunks that have grown.
  const Planted& at(Place2 chunk) const { return *chunks_.at(chunk); }
  // Forgets chunks that are further than this from a place, counted in chunks.
  void forget(Place2 middle, int distance);

 private:
  void plant(Place2 chunk, Planted& planted) const;

  std::map<Place2, std::unique_ptr<Planted>> chunks_;
};

}  // namespace game
