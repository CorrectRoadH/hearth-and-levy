#include "land/course.hpp"

namespace game {

namespace {

constexpr double step = 10;   // metres between points on the curve
constexpr double cell = 128;  // metres, for looking up pieces of the curve

int keyOf(int i, int j) { return i * 4096 + j; }

// Catmull-Rom: passes through every point without a corner.
std::vector<Course::Point> curveThrough(const std::vector<Course::Point>& points) {
  std::vector<Course::Point> curve{points[0]};
  for (size_t i = 0; i + 1 < points.size(); i++) {
    const auto &b = points[i], &c = points[i + 1];
    const auto &a = i ? points[i - 1] : b, &d = i + 2 < points.size() ? points[i + 2] : c;
    const auto bend = [](double p, double q, double r, double s, double t) {
      const double u = r - p, v = 2 * p - 5 * q + 4 * r - s, w = 3 * q - p - 3 * r + s;
      return q + 0.5 * t * (u + t * (v + t * w));
    };
    const int steps = int(std::ceil(std::hypot(c.x - b.x, c.z - b.z) / step));
    for (int s = 1; s <= steps; s++) {
      const double t = double(s) / steps;
      curve.push_back({bend(a.x, b.x, c.x, d.x, t), bend(a.z, b.z, c.z, d.z, t), b.level + (c.level - b.level) * t,
                       b.width + (c.width - b.width) * t});
    }
  }
  return curve;
}

}  // namespace

Course::Course(const std::vector<Point>& points, double reach) : reach_(reach), points_(curveThrough(points)) {
  for (uint32_t n = 0; n + 1 < points_.size(); n++) {
    const Point &a = points_[n], &b = points_[n + 1];
    const int x0 = int(std::floor((std::min(a.x, b.x) - reach) / cell)), x1 = int(std::floor((std::max(a.x, b.x) + reach) / cell));
    const int z0 = int(std::floor((std::min(a.z, b.z) - reach) / cell)), z1 = int(std::floor((std::max(a.z, b.z) + reach) / cell));
    for (int j = z0; j <= z1; j++)
      for (int i = x0; i <= x1; i++) cells_[keyOf(i, j)].push_back(n);
  }
}

Course::Near Course::near(double x, double z) const {
  const auto found = cells_.find(keyOf(int(std::floor(x / cell)), int(std::floor(z / cell))));
  if (found == cells_.end()) return {};
  double distance = reach_, along = -1;
  uint32_t piece = 0;
  for (const uint32_t i : found->second) {
    const Point &a = points_[i], &b = points_[i + 1];
    const double dx = b.x - a.x, dz = b.z - a.z;
    const double t = clamp(((x - a.x) * dx + (z - a.z) * dz) / (dx * dx + dz * dz));
    const double d = std::hypot(a.x + dx * t - x, a.z + dz * t - z);
    if (d >= distance) continue;
    distance = d;
    along = t;
    piece = i;
  }
  if (along < 0) return {};
  const Point &a = points_[piece], &b = points_[piece + 1];
  return {distance, a.level + (b.level - a.level) * along, a.width + (b.width - a.width) * along};
}

}  // namespace game
