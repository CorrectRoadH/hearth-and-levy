// Repeatable randomness and smooth noise. The same spot gives the same answer on every visit,
// so the world never has to be stored.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace game {

inline constexpr double pi = std::numbers::pi;
using Spot2 = std::array<double, 2>;  // x and z on the ground, in metres

constexpr double clamp(double value, double low = 0, double high = 1) { return std::min(high, std::max(low, value)); }
constexpr double mix(double from, double to, double t) { return from + (to - from) * t; }
constexpr double smooth(double low, double high, double value) {
  const double t = clamp((value - low) / (high - low));
  return t * t * (3 - 2 * t);
}

// The lower or the higher of two values, with the corner between them rounded over about `width`.
inline double softMin(double a, double b, double width) {
  const double h = std::max(width - std::abs(a - b), 0.0) / width;
  return std::min(a, b) - h * h * width / 4;
}
inline double softMax(double a, double b, double width) { return -softMin(-a, -b, width); }

// 0 to 1 for a whole-numbered place.
double hash(int i, int j, int salt = 0);

// Smooth bumps between -1 and 1, about one unit apart.
double noise(double x, double z, int salt = 0);

// Bumps on bumps. Each octave is half as high and turned, so that no grid shows.
double hills(double x, double z, int octaves, int salt = 0);

// Splits the plane into uneven cells, about one unit wide.
struct Cell {
  double border;       // distance to the nearest border
  double smoothed;     // the same without creases where two borders are equally near
  double middle;       // distance to the middle of the cell
  double luck;         // numbers from 0 to 1 that belong to the cell and to that border
  double border_luck;
};
Cell cellAt(double x, double z, int salt = 0, double unevenness = 0.7);

// A stream of random numbers from a seed.
class Random {
 public:
  explicit Random(double seed) : state_(uint32_t(int64_t(seed))) {}
  double operator()();

 private:
  uint32_t state_;
};

}  // namespace game
