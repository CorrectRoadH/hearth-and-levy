// All the water of the map. Every lake has its own height, and a brook or river carries it downhill
// to the sea. Streams start from a lake or a spring pool, never from nothing.
#pragma once
#include <string>
#include <vector>

namespace game {

inline constexpr double dry_level = -1000;  // the water level where there is none
inline constexpr double shore = 24;         // metres from the water at which its level still matters

// Uneven ovals: middle, surface height, size, how long they are and which way they point.
struct Lake {
  std::string title;
  double x, z, level, radius, stretch, turn;
};
extern const std::vector<Lake> lakes;

// What lakes, streams and the sea make of a spot.
struct WaterSpot {
  double edge;         // metres to the nearest shore, negative in the water
  double stream;       // the same for streams only
  double level;        // the height of that water
  double roof, floor;  // between which the land has to stay
  double sea;          // metres to the beach in the south
};
// Pools in the fen are not counted, they lie wherever the ground dips below `fenLevel`.
WaterSpot waterAt(double x, double z);

// Height of the ground water in the fen, level with the river that runs through it from north to south.
double fenLevel(double z);

}  // namespace game
