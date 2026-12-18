#include "land/landforms.hpp"

namespace game {

namespace {

double part(double value) { return value - std::floor(value); }

// A wave that climbs slowly and falls off fast. `lean` is the share of it that climbs.
double saw(double phase, double lean) {
  const double t = part(phase);
  return t < lean ? t / lean : (1 - t) / (1 - lean);
}
double rounded(double t) { return t * t * (3 - 2 * t); }

}  // namespace

Cell dellAt(double x, double z) { return cellAt(x / 105 + 0.25 * noise(x / 70, z / 70, 141), z / 105, 140); }
double gullyAt(double x, double z) { return (x * 0.5 + z * 0.866 + 9 * noise(x / 45, z / 45, 150)) / 27; }
double duneAt(double x, double z) { return -z / 34 + 1.5 * hills(x / 95, z / 95, 2, 190); }
double scarpAt(double x, double z) { return (z + 50 * noise(x / 170, z / 170, 200)) / -150; }

namespace landform {

double swells(double x, double z) { return 1.5 * hills(x / 34, z / 34, 1, 110) + 0.05 * noise(x / 4, z / 4, 111); }

double plain(double x, double z) { return 0.5 * hills(x / 130, z / 130, 1, 120) + 0.03 * noise(x / 5, z / 5, 121); }

double pits(double x, double z) { return 0.75 * hills(x / 6.2, z / 6.2, 2, 130) + 0.9 * hills(x / 60, z / 60, 1, 132); }

double dells(double x, double z) { return 34 * (dellAt(x, z).smoothed - 0.1); }

double gullies(double x, double z) {
  const double t = std::abs(part(gullyAt(x, z)) * 2 - 1);  // 0 in the gully, 1 on the spur
  return 5.4 * (std::sqrt(t * t + 0.01) - 0.5) + 0.12 * noise(x / 3, z / 3, 151);
}

// Gaps in the bands let a walker through.
double crags(double x, double z) {
  constexpr double step = 4.2;
  const double climb = 16 * hills(x / 120, z / 120, 2, 160) / step;
  const double gap = smooth(-0.05, -0.35, noise(x / 19, z / 19, 162));
  const double face = mix(0.17, 0.75, gap);
  return step * (std::floor(climb) + smooth(1 - face, 1, part(climb))) + 0.35 * hills(x / 3.4, z / 3.4, 2, 163);
}

double knolls(double x, double z) {
  const Cell cell = cellAt(x / 30, z / 30, 170, 0.5);
  const double radius = 6 + 3.5 * cell.luck;
  const double mound = clamp(1 - cell.middle * 30 / radius);
  return (1.3 + 1.5 * cell.luck) * rounded(mound) + 0.5 * hills(x / 150, z / 150, 1, 172);
}

double bog(double x, double z) { return 0.62 * hills(x / 21, z / 21, 2, 180) + 0.13 * noise(x / 2.6, z / 2.6, 182); }

// A long slope toward the wind from the sea, a steep one behind.
double dunes(double x, double z) {
  const double tall = 2.1 + 1.6 * noise(x / 60, z / 60, 192);
  return tall * (rounded(saw(duneAt(x, z), 0.68)) - 0.5);
}

// On hillsides that look south.
double steps(double x, double z) {
  constexpr double step = 1.7;
  const double hill = saw(scarpAt(x, z), scarp);
  const double level = (20 * hill + 2.2 * hills(x / 50, z / 50, 1, 201)) / step;
  return step * (std::floor(level) + smooth(0.74, 1, part(level))) - 10;
}

double cracks(double x, double z) {
  const double bend = 2.2 * noise(x / 7, z / 7, 212);
  const Cell cell = cellAt((x + bend) / 17, (z - bend) / 17, 210, 0.9);
  return (1.9 + 1.4 * cell.luck) * smooth(0, 0.17, cell.border) + 0.12 * noise(x / 1.7, z / 1.7, 213) - 2;
}

double whalebacks(double x, double z) {
  const double along = (x * 0.35 + z * 0.94) / 70;
  const double across = (x * 0.94 - z * 0.35) / 25 + 0.5 * noise(x / 60, z / 60, 221);
  const double back = std::sin(across * pi);  // up and down again every 50 metres
  return 2.5 * back * (0.75 + 0.5 * noise(along, std::floor(across / 2), 220));
}

double downs(double x, double z) {
  return 30 * (cellAt(x / 210 + 0.3 * noise(x / 160, z / 160, 231), z / 210, 230).smoothed - 0.1);
}

}  // namespace landform
}  // namespace game
