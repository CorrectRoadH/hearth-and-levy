#include "land/map.hpp"

#include <limits>

#include "land/openness.hpp"
#include "land/places.hpp"
#include "land/roads.hpp"

namespace game {

namespace {

constexpr double border_width = 190;  // metres over which the height of one region turns into that of the next
constexpr double blend_width = 60;    // metres over which soil and the lie of the land do
constexpr double field_long = 62, field_wide = 44;  // metres
// Mountains too steep to climb close the map in the north and east. The sea does in the south and west.
constexpr double wall_width = 150, wall_slope = 1.5, wall_height = 45;  // metres, and rise per metre

size_t fen() {
  static const size_t index = regionNamed("fen");
  return index;
}

// Metres to every region, beyond the nearest one.
std::vector<double> regionDistances(double x, double z) {
  const auto bend = [&](int salt) {
    return 190 * hills(x / 390, z / 390, 3, salt) + 9 * noise(x / 24, z / 24, salt + 3);
  };
  const double wx = x + bend(60), wz = z + bend(64);
  std::vector<double> distances(regions.size(), std::numeric_limits<double>::infinity());
  double nearest = std::numeric_limits<double>::infinity();
  for (size_t i = 0; i < regions.size(); i++)
    for (const auto& [sx, sz] : regions[i].sites) {
      const double distance = std::hypot(wx - sx, wz - sz);
      distances[i] = std::min(distances[i], distance);
      nearest = std::min(nearest, distance);
    }
  for (double& distance : distances) distance -= nearest;
  return distances;
}

Shares sharesOf(const std::vector<double>& distances, double width) {
  Shares found;
  double total = 0;
  for (size_t i = 0; i < distances.size(); i++) {
    const double weight = smooth(width, 0, distances[i]);
    if (weight <= 0) continue;
    found.push_back({i, weight});
    total += weight;
  }
  for (Share& share : found) share.weight /= total;
  return found;
}

double wallAt(double x, double z, double sea) {
  const double wobble = 75 * hills(x / 190, z / 190, 2, 90);
  const double inside = std::min(z, -x) + half_map + wobble;
  return clamp((wall_width - inside) * wall_slope, 0, wall_height) * smooth(0, 60, sea);
}

// Height of the ground, and the water that shapes it.
struct Ground {
  double height, road;
  Shares regions;
  WaterSpot water;
};

Ground groundAt(double x, double z) {
  const auto distances = regionDistances(x, z);
  const double road = roadDistance(x, z);
  double land = 0;
  for (const auto& [region, weight] : sharesOf(distances, border_width))
    land += weight * (regions[region].height + (region == fen() ? fenLevel(z) : 0));
  // Roads pick the gentle ground. In the fen there is none, so they run between the pools.
  const double calm = smooth(4, 22, road);
  Shares shares = sharesOf(distances, blend_width);
  for (const auto& [region, weight] : shares)
    land += weight * (region == fen() ? 1 : calm) * regions[region].form(x, z);

  WaterSpot water = waterAt(x, z);
  if (shareOf(shares, fen()) > 0.3 && water.edge > 5) water.level = fenLevel(z);
  else if (water.edge > shore) water.level = dry_level;
  land += wallAt(x, z, water.sea);
  double height = softMin(softMax(land, water.floor, 1), water.roof, 1.2);
  if (road < 12 && water.level > dry_level) {
    const double ford = mix(-0.2, 0.42, smooth(-0.5, 3.5, water.stream));
    height = std::max(height, water.level + ford - std::max(0.0, road - 2.2) * 0.35);
  }
  return {height, road, std::move(shares), water};
}

// The field a spot lies in: a number that belongs to it, and metres to its edge.
std::pair<size_t, double> fieldAt(double x, double z) {
  const double sine = std::sin(field_turn), cosine = std::cos(field_turn);
  const double bend = 5 * noise(x / 90, z / 90, 50);
  const double u = x * cosine + z * sine + bend, v = z * cosine - x * sine + bend;
  const double row = std::floor(v / field_wide);
  const double shifted = u + hash(int(row), 0, 51) * field_long;
  const double column = std::floor(shifted / field_long);
  const double a = shifted - column * field_long, b = v - row * field_wide;
  return {size_t(hash(int(column), int(row), 52) * 1e6), std::min({a, field_long - a, b, field_wide - b})};
}

double opennessAt(double x, double z, const Shares& shares, double edge) {
  double open = 0;
  for (const auto& [region, weight] : shares) open += weight * openShare(regions[region], x, z);
  return std::max({open, clearingAt(x, z), smooth(7, 2, edge)});
}

Layer soilOf(Crop crop) {
  switch (crop) {
    case Crop::wheat: case Crop::barley: case Crop::hay: case Crop::rapeseed: case Crop::orchard: return Layer::meadow;
    case Crop::fallow: case Crop::olives: return Layer::dry;
    default: return Layer::dirt;  // others lie bare
  }
}

}  // namespace

Shares regionsAt(double x, double z) { return sharesOf(regionDistances(x, z), blend_width); }

double shareOf(const Shares& shares, size_t region) {
  const auto found = std::ranges::find(shares, region, &Share::region);
  return found == shares.end() ? 0 : found->weight;
}

double heightAt(double x, double z) { return groundAt(x, z).height; }

std::optional<Field> cropAt(double x, double z, const Shares& shares, double open) {
  const auto [region, weight] = *std::ranges::max_element(shares, {}, &Share::weight);
  const auto& fields = regions[region].fields;
  if (fields.empty() || weight < 0.8 || open < 0.99) return {};
  const auto [number, border] = fieldAt(x, z);
  return Field{fields[number % fields.size()], border};
}

Spot spotAt(double x, double z, double slope) {
  auto [height, road, shares, water] = groundAt(x, z);
  const double open = opennessAt(x, z, shares, water.edge);
  Spot spot{x, z, height, water.level, height - water.level, slope, water.edge, water.sea, road, open, std::move(shares), {}};
  if (water.edge > 9 && road > 5 && clearingAt(x, z) < 0.5) spot.field = cropAt(x, z, spot.regions, open);
  return spot;
}

std::array<double, layer_count> soilAt(const Spot& spot) {
  std::array<double, layer_count> weights{};
  const auto add = [&](Layer layer, double weight) { weights[size_t(layer)] += weight; };
  for (const auto& [region, weight] : spot.regions) {
    for (const auto& [layer, share] : regions[region].soil_open) add(layer, share * weight * spot.open);
    for (const auto& [layer, share] : regions[region].soil_shaded) add(layer, share * weight * (1 - spot.open));
  }
  // Lays one soil over the others.
  const auto cover = [&](Layer layer, double share) {
    if (share <= 0) return;
    for (double& weight : weights) weight *= 1 - share;
    add(layer, share);
  };
  const double rough = noise(spot.x / 2.1, spot.z / 2.1, 91);
  if (spot.field && spot.field->border > 1.5) cover(soilOf(spot.field->crop), smooth(1.5, 2.6, spot.field->border));
  cover(Layer::gravel, smooth(0.5, 0.8, spot.slope + 0.1 * rough));
  // Beds and banks: sand along the sea, mud in the fen, gravel everywhere else.
  const double wet = smooth(0.3, 0.06, spot.above + 0.08 * rough);
  cover(Layer::gravel, wet);
  cover(Layer::mud, wet * clamp(shareOf(spot.regions, fen())));
  cover(Layer::sand, wet * smooth(130, 60, spot.sea));
  cover(Layer::dirt, smooth(road_width + 0.7, road_width - 0.5, spot.road + 0.45 * rough) * smooth(-0.1, 0.25, spot.above));
  return weights;
}

}  // namespace game
