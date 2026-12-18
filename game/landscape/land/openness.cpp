#include "land/openness.hpp"

#include <limits>

#include "land/landforms.hpp"
#include "land/regions.hpp"

namespace game {

namespace {

constexpr double soft = 2.5;    // metres over which the edge of a wood fades
constexpr int samples = 5000;
constexpr double around = 420;  // metres

// Metres to the nearest of a loose net: winding gaps, and here and there a wide clearing.
double toClearing(double x, double z, double size, int salt) {
  const double wx = x + 21 * hills(x / 46, z / 46, 2, salt), wz = z + 21 * hills(x / 46, z / 46, 2, salt + 4);
  const Cell cell = cellAt(wx / size, wz / size, salt + 8, 0.95);
  const double gap = cell.border_luck < 0.7 ? cell.border * size : std::numeric_limits<double>::infinity();
  return std::min(gap, size * (cell.middle - 0.36 * smooth(0.35, 1, cell.luck)));
}

double toWhole(double value) { return std::abs(value - std::floor(value + 0.5)); }

// Metres to the middle of the nearest strip. Strips lie `apart` from each other and bend, and
// every so often one is joined to the next.
double toStrip(double phase, double apart, double x, double z, int salt) {
  const double rung = x / 170 + hash(int(std::floor(phase)), 0, salt) + 0.22 * hills(x / 60, z / 60, 2, salt + 1);
  return std::min(toWhole(phase) * apart, toWhole(rung) * 170);
}

// What a pattern has to reach for a region to get its share of open ground. Measured once, at
// spots spread evenly around the middles of the region.
double thresholdFor(const Region& region) {
  static const std::vector<double> thresholds = [] {
    std::vector<double> all;
    for (const Region& region : regions) {
      std::vector<double> spots(samples);
      for (int k = 0; k < samples; k++) {
        const auto& [x, z] = region.sites[size_t(k) % region.sites.size()];
        const double far = around * std::sqrt((k + 0.5) / samples), turn = k * 2.3999632;
        spots[size_t(k)] = region.woods(x + far * std::cos(turn), z + far * std::sin(turn));
      }
      std::ranges::sort(spots);
      all.push_back(spots[size_t((1 - region.open) * (samples - 1))]);
    }
    return all;
  }();
  return thresholds[size_t(&region - regions.data())];
}

}  // namespace

namespace woods {

double glades(double x, double z) { return -toClearing(x, z, 76, 264); }
double copses(double x, double z) { return toClearing(x, z, 76, 280); }
double scattered(double x, double z) { return 20 * hills(x / 22, z / 22, 2, 300); }
double hilltops(double x, double z) { return -dellAt(x, z).border * 105 + 4 * noise(x / 40, z / 40, 310); }
double spurs(double x, double z) { return -toStrip(gullyAt(x, z) / 3, 81, x, z, 320) + 4 * noise(x / 33, z / 33, 321); }
double hollows(double x, double z) {
  return toStrip((duneAt(x, z) + 0.15) / 2, 68, x, z, 330) + 6 * noise(x / 46, z / 46, 331);
}
double scarps(double x, double z) {
  return toStrip(scarpAt(x, z) + (1 - scarp) / 2, 150, x, z, 340) + 4 * noise(x / 30, z / 30, 341);
}

// Round every block of four fields, see map.cpp.
double hedges(double x, double z) {
  const double u = x * 0.94 + z * 0.342, v = z * 0.94 - x * 0.342;
  const double bend = 9 * noise(x / 70, z / 70, 360);
  return std::min(toWhole((u + bend) / 118) * 118, toWhole((v + bend) / 92) * 92) + 3 * noise(x / 26, z / 26, 361);
}

}  // namespace woods

double openShare(const Region& region, double x, double z) {
  return smooth(-soft, soft, region.woods(x, z) - thresholdFor(region));
}

}  // namespace game
