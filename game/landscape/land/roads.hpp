// The roads that join the named places.
#pragma once

namespace game {

inline constexpr double road_width = 1.5;  // metres to either side

// Metres to the middle of the nearest road, or infinity beyond sixty.
double roadDistance(double x, double z);

}  // namespace game
