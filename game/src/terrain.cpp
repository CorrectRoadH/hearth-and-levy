#include "terrain.hpp"
#include "steady.hpp"
#include "rts/extent.hpp"
#include "land/noise.hpp"
#include <algorithm>
#include <array>

namespace battle {
namespace {
using game::hills, game::noise, game::smooth;

// Broken ridgelines beyond the settled terraces. The long axis of each
// spur follows the valley. Leave saddles between the heads of the streams.
struct Spur {
  double x, z, radiusX, radiusZ, slope, rise;
  double height(double u, double v) const {
    const double a = (u - x + slope * (v - z)) / radiusX, b = (v - z) / radiusZ;
    const double r = a * a + b * b;
    if (r >= 1) return 0;
    return rise * (1 - r) * (1 - r);
  }
};

constexpr Spur foothills[] {
  {-181,    9, 66,  85, -.19, 15.2}, {-225,  -31, 86,  94, .32, 15.8},
  {-194, -113, 62,  97,  .28, 18.4}, {-161,   98, 43,  58, .11,  7.1},
  { 175,  -26, 60,  88,  .19, 14.3}, { 212,   73, 85,  83, .37, 17.3},
  { 176, -118, 46,  61,  .31,  9.5}, { 228, -156, 80, 110, .15, 15.2},
  { -47,  -39, 32,  52,  .12,  5.3}, {  41,  -78, 38,  57, .24,  7.2},
  { -44,   22, 30,  43, -.18,  4.2}, {  48,   12, 32,  51, .08,  4.8},
  { -32,  106, 32,  40,  .22,  4.3}, {  45,  109, 38,  46, .27,  6.8},
  {-105, -192, 82,  64,  .28, 14.8}, {  95, -210, 93,  74, .34, 17.9},
  { -75,  216, 97,  87, -.23, 15.9}, { 110,  197, 76,  64, .38, 12.8},
  {  -7, -172, 57,  53, -.17,  8.4}, {  22,  240, 74,  87, .16, 15.3},
};

double sculpt(double x, double z) {
  const double u = x + 3.8 * noise(.019 * x, .015 * z, 43);
  const double v = z + 5.1 * noise(.014 * x, .02 * z, 14);
  double ridge = 0;
  for (const auto& spur : foothills) ridge += spur.height(u, v);
  // The three fords are also the low passes through the central hills.
  // Keep long bridge decks and abutments clear of abrupt changes in grade.
  const double crossing = std::min({std::abs(z + 106), std::abs(z + 16), std::abs(z - 66)});
  const double pass = 1 - smooth(33., 56., std::abs(x));
  const double floodplain = pass * smooth(31., 4., crossing);
  ridge *= 1 - .88 * floodplain;
  const double upland = smooth(.5, 10., ridge);
  const double roll = hills(.010 * x, .013 * z, 3, 734);
  const double fold = hills(.025 * u, .025 * v, 3, 314);
  const double grassland = .65 + 1.28 * roll + .48 * fold;
  const double highland = ridge + upland * (3.4 * roll + 1.8 * fold);
  const double rise = (1 - .83 * floodplain) * grassland + highland;
  // A shallow central flat also serves the close character inspection field.
  const double valley = smooth(16., 43., steady::hypot(x, z));
  return valley * rise + (.16 + .12 * upland) * hills(.082 * x, .085 * z, 2, 802) * valley;
}

// Build the regional relief once, independently of the camera's moving
// chunk window. A headless host and every client use the same fixed grid.
struct Terrain {
  static constexpr int half = int(rts::edge) + 33;
  static constexpr int size = 2 * half + 1;
  std::array<float, size * size> land;
  Terrain() {
    for (int z = 0; z < size; ++z)
      for (int x = 0; x < size; ++x)
        land[z * size + x] = float(sculpt(x - half, z - half));
  }
  float at(float x, float z) const {
    const float u = std::clamp(x + half, 0.f, float(size - 1));
    const float v = std::clamp(z + half, 0.f, float(size - 1));
    const int i = std::min(int(u), size - 2), j = std::min(int(v), size - 2);
    const float* p = &land[j * size + i];
    const float a = p[0] + (u - i) * (p[1] - p[0]);
    const float b = p[size] + (u - i) * (p[size + 1] - p[size]);
    return a + (v - j) * (b - a);
  }
};
} // namespace

float heightAt(float x, float z) {
  static const Terrain terrain;
  return terrain.at(x, z) + .24f * steady::sin(x * .124f + z * .055f)
       + .18f * steady::cos(z * .203f - x * .041f) + .045f * steady::sin(x * .7f + z * .48f);
}
} // namespace battle
