#include "land/water.hpp"

#include <limits>

#include "land/course.hpp"
#include "land/noise.hpp"

namespace game {

constexpr double sea_level = 0;
constexpr double reach = 420;  // metres around a stream that its valley may shape
constexpr double cliff = 2.4;  // rise per metre
constexpr double infinity = std::numeric_limits<double>::infinity();

const std::vector<Lake> lakes = {
    {"Cloudmirror Tarn", -270, -1560, 33, 62, 1.9, 1.2},
    {"Stillmere", -640, 60, 8, 66, 1.5, 0.5},
    {"Black Eye", -1130, -1080, 29, 27, 1.2, 1},
    {"Hagwater", 1560, -1010, 27, 30, 1.3, 2.2},
    {"Moorpool", 1500, -120, 24, 26, 1.7, 0.2},
    {"Dewpond", -420, 930, 7, 17, 1.3, 0.7},
    {"Bell Spring", -1400, 676, 20, 9, 1.2, 0},
};

namespace {

// The Greywater, from the tarn through Emberwood, Goldacre and the fen to the sea. Like all streams it lists
// x, z, the height of the water and its width.
const std::vector<Course::Point> greywater = {
    {-262, -1500, 33, 5}, {-236, -1420, 32.9, 5}, {-190, -1260, 27, 5}, {60, -1060, 18.5, 6}, {130, -820, 14, 7},
    {-20, -560, 10.5, 8}, {-90, -330, 8, 9}, {60, -120, 6.4, 10}, {150, 80, 5.4, 11}, {70, 300, 4.4, 12},
    {120, 520, 3.2, 13}, {300, 700, 2, 14}, {260, 900, 1.3, 15}, {130, 1080, 1.2, 15}, {240, 1330, 1, 16},
    {330, 1580, 0, 24}, {340, 1900, 0, 30}};

const std::vector<Course>& streams() {
  static const std::vector<Course> all = {
      Course(greywater, reach),
      // Out of Stillmere into the Greywater.
      Course({{-560, 40, 8, 4}, {-480, -10, 7.9, 4}, {-330, 40, 7.4, 4}, {-190, -30, 6.9, 4}, {-30, -60, 6.5, 4},
              {70, -110, 6.35, 4}},
             reach),
      // Out of the Black Eye, along the Elderwood into Stillmere.
      Course({{-1130, -1080, 29, 3}, {-1250, -900, 26, 3}, {-1330, -690, 21, 3}, {-1300, -480, 17, 3},
              {-1120, -330, 13, 4}, {-980, -160, 10, 4}, {-840, -90, 8.6, 4}, {-700, 40, 8, 4}},
             reach),
      // From Hagwater over the heath to Moorpool, then past the fields into the fen.
      Course({{1560, -1010, 27, 3}, {1538, -950, 26.95, 3}, {1500, -800, 26.4, 3}, {1580, -560, 25.6, 3},
              {1540, -320, 24.6, 3}, {1500, -120, 24, 3}, {1350, 60, 18, 3}, {1180, 300, 8.8, 4}, {1010, 560, 6, 4},
              {880, 720, 4, 4}, {700, 800, 2.4, 5}, {520, 780, 1.85, 5}, {285, 770, 1.75, 5}},
             reach),
      // Out of the Dewpond into the fen.
      Course({{-420, 930, 7, 2.5}, {-398, 962, 6.9, 2.5}, {-330, 1060, 3.6, 2.5}, {-200, 1170, 1.4, 3},
              {-60, 1190, 1.2, 3}, {125, 1090, 1.2, 3}},
             reach),
      // From Bell Spring down to the western sea.
      Course({{-1400, 676, 20, 2.5}, {-1560, 770, 15, 3}, {-1740, 730, 10, 3}, {-1880, 800, 6, 3}, {-2040, 830, 0, 4}},
             reach),
  };
  return all;
}

double square(double value) { return value * value; }

// The land ends at the sea in the south, over a beach, and in the west, below cliffs.
double southernShore(double x) {
  return 1660 + 110 * std::sin(x * 0.0027 + 0.8) + 46 * std::sin(x * 0.0083) -
         60 * std::exp(-square((x - 330) / 150)) + 90 * noise(x / 190, 0, 72);
}
double westernShore(double z) { return -1950 + 34 * noise(z / 170, 0, 73) + 12 * noise(z / 45, 0, 74); }

double lakeEdge(const Lake& lake, double x, double z) {
  const double dx = x - lake.x, dz = z - lake.z, sine = std::sin(lake.turn), cosine = std::cos(lake.turn);
  const double far = std::hypot((dx * cosine + dz * sine) / lake.stretch, dz * cosine - dx * sine);
  return (far - lake.radius) * mix(1, lake.stretch, 0.4);
}

// How high the land may rise near water, relative to its surface. Shores start flat and steepen
// with distance, which cuts valleys wherever a stream meets high ground.
double beach(double edge, double gentle, double deepest) {
  return edge < 0 ? std::max(0.3 + edge * gentle * 1.6, deepest)
                  : 0.3 + edge * gentle * 0.5 + edge * edge * gentle / 110;
}

// How low it may lie: a bank holds the water in, then falls away.
double bank(double edge) {
  return edge < 0 ? 0.25 + edge * 1.5 : 0.25 + std::min(edge * 0.06, 0.45) - std::max(0.0, edge - shore) * 0.2;
}

}  // namespace

WaterSpot waterAt(double x, double z) {
  const double wobble = 3.2 * noise(x / 17, z / 17, 70) + 1.3 * noise(x / 6, z / 6, 71);
  WaterSpot found{infinity, infinity, dry_level, infinity, -infinity, infinity};
  const auto meet = [&](double edge, double level, double roof) {
    if (edge < found.edge) {
      found.edge = edge;
      found.level = level;
    }
    found.roof = std::min(found.roof, level + roof);
    found.floor = std::max(found.floor, level + bank(edge));
  };
  for (const Course& course : streams()) {
    const auto [distance, level, width] = course.near(x, z);
    if (distance == infinity) continue;
    const double edge = distance - width / 2 + wobble * std::min(0.55, width / 14);
    found.stream = std::min(found.stream, edge);
    meet(edge, level, beach(edge, 0.42, -0.32 * std::sqrt(width)));
  }
  for (const Lake& lake : lakes) {
    const double edge = lakeEdge(lake, x, z) + wobble * std::min(1.0, lake.radius / 30);
    if (edge < reach) meet(edge, lake.level, beach(edge, 0.34, -2.1));
  }
  const double south = southernShore(x) - z + wobble * 3;
  meet(south, sea_level, beach(south, 0.055, -6));
  const double west = x - westernShore(z) + wobble;
  meet(west, sea_level, west * cliff - 1);
  found.sea = south;
  return found;
}

double fenLevel(double z) {
  size_t i = 1;
  while (i + 1 < greywater.size() && greywater[i].z <= z) i++;
  const auto &from = greywater[i - 1], &to = greywater[i];
  return mix(from.level, to.level, clamp((z - from.z) / (to.z - from.z)));
}

}  // namespace game
