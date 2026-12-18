#include "land/patch.hpp"

#include "land/places.hpp"

namespace game {

constexpr double far = 1000;  // metres, instead of infinity

// Weights of a curve that passes through four values and bends smoothly.
static std::array<double, 4> cubic(double t) {
  return {((2 - t) * t - 1) * t * 0.5, ((3 * t - 5) * t * t + 2) * 0.5, ((4 - 3 * t) * t + 1) * t * 0.5,
          (t - 1) * t * t * 0.5};
}

Patch::Patch(int i, int j) : corner{i * chunk_metres, j * chunk_metres} {
  for (int k = 0; k < nodes * nodes; k++)
    heights_[size_t(k)] = float(game::heightAt(corner[0] - 1 + k % nodes, corner[1] - 1 + k / nodes));
  for (int k = 0; k < broad_nodes * broad_nodes; k++) {
    const int dx = k % broad_nodes * broad, dz = k / broad_nodes * broad;
    const Spot spot = game::spotAt(corner[0] + dx, corner[1] + dz, slopeAt(dx + 1, dz + 1));
    const auto n = size_t(k);
    edge_[n] = float(std::min(spot.edge, far));
    sea_[n] = float(std::min(spot.sea, far));
    road_[n] = float(std::min(spot.road, far));
    open_[n] = float(spot.open);
    slope_[n] = float(spot.slope);
    level_[n] = float(spot.level);
    for (const auto& [region, weight] : spot.regions) {
      auto found = std::ranges::find(regions, region);
      if (found == regions.end()) {
        found = regions.insert(found, region);
        weights_.emplace_back();
      }
      weights_[size_t(found - regions.begin())][n] = float(weight);
    }
  }
}

double Patch::slopeAt(int column, int row) const {
  const auto at = [&](int c, int r) { return double(heights_[size_t(r * nodes + c)]); };
  return std::hypot(at(column + 1, row) - at(column - 1, row), at(column, row + 1) - at(column, row - 1)) / 2;
}

double Patch::heightAt(double x, double z) const {
  const double u = x - corner[0] + 1, v = z - corner[1] + 1;
  const int i = std::min(nodes - 3, int(std::floor(u))), j = std::min(nodes - 3, int(std::floor(v)));
  const auto across = cubic(u - i), along = cubic(v - j);
  double sum = 0;
  for (int b = 0; b < 4; b++)
    for (int a = 0; a < 4; a++)
      sum += double(heights_[size_t((j - 1 + b) * nodes + i - 1 + a)]) * across[size_t(a)] * along[size_t(b)];
  return sum;
}

Spot Patch::spotAt(double x, double z) const {
  const double u = (x - corner[0]) / broad, v = (z - corner[1]) / broad;
  const int i = std::min(broad_nodes - 2, int(std::floor(u))), j = std::min(broad_nodes - 2, int(std::floor(v)));
  const double s = u - i, t = v - j;
  const auto at = size_t(j * broad_nodes + i);
  const auto read = [&](const Broad& grid) {
    return (double(grid[at]) * (1 - s) + double(grid[at + 1]) * s) * (1 - t) +
           (double(grid[at + broad_nodes]) * (1 - s) + double(grid[at + broad_nodes + 1]) * s) * t;
  };
  Spot spot;
  spot.x = x;
  spot.z = z;
  spot.edge = read(edge_);
  spot.sea = read(sea_);
  spot.road = read(road_);
  spot.open = read(open_);
  spot.slope = read(slope_);
  spot.level = read(level_);
  for (size_t n = 0; n < regions.size(); n++)
    if (const double weight = read(weights_[n]); weight > 0) spot.regions.push_back({regions[n], weight});
  spot.height = heightAt(x, z);
  spot.above = spot.height - spot.level;
  if (spot.edge > 9 && spot.road > 5 && clearingAt(x, z) < 0.5) spot.field = cropAt(x, z, spot.regions, spot.open);
  return spot;
}

void Patch::paint(std::vector<float>& heights, std::vector<uint8_t>& soil) const {
  constexpr size_t side = ISO_CHUNK_TEXELS, count = side * side;
  heights.resize(count * 2);
  soil.resize(count * layer_count);
  for (size_t k = 0; k < count; k++) {
    const Spot spot = spotAt(corner[0] + (double(k % side) + 0.5) / side * chunk_metres,
                             corner[1] + (double(k / side) + 0.5) / side * chunk_metres);
    heights[k * 2] = float(spot.height);
    heights[k * 2 + 1] = float(spot.level);
    const auto weights = soilAt(spot);
    for (size_t layer = 0; layer < layer_count; layer++)
      soil[layer / 4 * count * 4 + k * 4 + layer % 4] = uint8_t(std::floor(weights[layer] * 255 + 0.5));
  }
}

}  // namespace game
