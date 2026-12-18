#include "land/planter.hpp"

#include <execution>
#include <set>
#include <unordered_map>

#include "land/places.hpp"
#include "land/roads.hpp"
#include "land/turf.hpp"

namespace game {

namespace {

constexpr double roadside = 2.4;    // metres from the middle of a road that plants leave free
constexpr double turf_step = 1.45;  // metres between tufts, which are three metres wide
constexpr double dry_from = 0.25;   // metres above the water
constexpr double shrub = 1.6;       // metres, for plants whose recipe does not say how tall they are

double between(double value, double low, double high) { return value > low && value < high ? 1 : 0; }

// The chance that a spot suits a plant.
double suits(const Growth& growth, const Spot& spot) {
  const double dry = spot.above > dry_from && !spot.field ? 1 : 0;
  switch (growth.where) {
    case Where::wood: return dry * (1 - spot.open);
    case Where::edge: return dry * 4 * spot.open * (1 - spot.open);
    case Where::open: return dry * spot.open;
    case Where::anywhere: return dry;
    case Where::damp: return dry * smooth(0.5, 0.75, dampnessAt(spot));
    case Where::crag: return dry * smooth(0.4, 0.6, spot.slope);
    case Where::roadside: return spot.above > dry_from ? between(spot.road, 2.9, 4.3) : 0;
    case Where::hedge: return spot.field ? between(spot.field->border, 0, 1.2) : 0;
    case Where::shallows: return between(spot.above, -0.4, 0.1);
    case Where::waterside: return between(spot.above, -0.15, 0.28);
    case Where::deep: return between(spot.above, -1.1, -0.35);
    case Where::beach: return dry * between(spot.sea, 4, 48);
    case Where::dune: return dry * smooth(30, 55, spot.sea) * spot.open;
    case Where::nowhere: break;
  }
  return spot.field && spot.field->crop == growth.crop && spot.field->border > 1.7 ? 1 : 0;
}

struct Circle {
  double x, z, radius;
};

// Circles that must not overlap.
class Room {
 public:
  void take(const Circle& circle) {
    forCells(circle, [&](int cell) {
      cells_[cell].push_back(circle);
      return true;
    });
  }
  bool fits(const Circle& circle) const {
    return forCells(circle, [&](int cell) {
      const auto found = cells_.find(cell);
      if (found == cells_.end()) return true;
      return std::ranges::none_of(found->second, [&](const Circle& other) {
        return std::hypot(other.x - circle.x, other.z - circle.z) < other.radius + circle.radius;
      });
    });
  }

 private:
  static bool forCells(const Circle& circle, auto&& visit) {
    const auto cellOf = [](double metres) { return int(std::floor(metres / 4)); };
    for (int j = cellOf(circle.z - circle.radius); j <= cellOf(circle.z + circle.radius); j++)
      for (int i = cellOf(circle.x - circle.radius); i <= cellOf(circle.x + circle.radius); i++)
        if (!visit(i * 4096 + j)) return false;
    return true;
  }
  std::unordered_map<int, std::vector<Circle>> cells_;
};

int turnOf(Place2 chunk) { return (chunk.first & 1) + 2 * (chunk.second & 1); }

// --- Where the features of a place lie ---------------------------------------

Spot2 around(const Spot2& place, const Feature& feature, double direction, Random& luck) {
  const double turn = 2 * pi * direction;
  const double near = feature.from * feature.from, wide = feature.to * feature.to;
  const double far = std::sqrt(near + (wide - near) * luck());
  return {place[0] + std::sin(turn) * far, place[1] + std::cos(turn) * far};
}

// Plants of a clump fill its circle evenly, a little shaken.
Spot2 inClump(const Spot2& place, const Feature& feature, int index, Random& luck) {
  const double turn = 2.4 * index + luck();
  const double far = feature.reach * std::sqrt((index + luck()) / feature.count);
  const double u = feature.spot[0] + std::sin(turn) * far, v = feature.spot[1] + std::cos(turn) * far;
  constexpr double half = std::numbers::sqrt2 / 2;
  return {place[0] + (u - v) * half, place[1] - (u + v) * half};
}

// The nearest to straight up the screen that no road runs through.
Spot2 behind(const Spot2& place, double far, double margin) {
  for (const double aside : {0.0, 0.35, -0.35, 0.7, -0.7, 1.05, -1.05}) {
    const double turn = pi / 4 + aside;
    const Spot2 spot{place[0] - std::sin(turn) * far, place[1] - std::cos(turn) * far};
    if (roadDistance(spot[0], spot[1]) > margin) return spot;
  }
  return place;
}

// Points on straight rows through a chunk. The rows run on into the next one.
std::vector<Spot2> rowsAcross(const Spot2& corner, const Spot2& rows) {
  const double sine = std::sin(field_turn), cosine = std::cos(field_turn);
  const auto [x0, z0] = corner;
  double low_u = 1e9, high_u = -1e9, low_v = 1e9, high_v = -1e9;
  for (const double x : {x0, x0 + chunk_metres})
    for (const double z : {z0, z0 + chunk_metres}) {
      const double u = x * cosine + z * sine, v = z * cosine - x * sine;
      low_u = std::min(low_u, u);
      high_u = std::max(high_u, u);
      low_v = std::min(low_v, v);
      high_v = std::max(high_v, v);
    }
  const auto [apart, along] = rows;
  std::vector<Spot2> found;
  for (int row = int(std::floor(low_v / apart)); row <= int(std::ceil(high_v / apart)); row++)
    for (int k = int(std::floor(low_u / along)); k <= int(std::ceil(high_u / along)); k++) {
      const double u = (k + 0.3 * (hash(k, row, 90) - 0.5)) * along, v = row * apart + 0.12 * (hash(k, row, 91) - 0.5);
      const double x = u * cosine - v * sine, z = u * sine + v * cosine;
      if (x >= x0 && z >= z0 && x < x0 + chunk_metres && z < z0 + chunk_metres) found.push_back({x, z});
    }
  return found;
}

// --- Planting ----------------------------------------------------------------

// Fills one chunk.
class Gardener {
 public:
  Gardener(const Patch& patch, Place2 chunk, std::vector<Plant>& plants)
      : patch_(patch), plants_(plants), random_(std::floor(hash(chunk.first, chunk.second, 7) * 2147483648.0)) {}

  void occupy(const Plant& plant) {
    const Species& species = all_species[plant.species];
    const double width = species.spacing * plant.scale / 2;
    const bool is_tree = species.kind == Kind::tree;
    if (is_tree) crowns_.take({plant.x, plant.z, width});
    floor_.take({plant.x, plant.z, is_tree ? species.trunk * plant.scale * 1.2 : width});
  }

  void setFeatures();
  void followRules();
  void layTurf();

 private:
  bool holds(double x, double z) const {
    return x >= patch_.corner[0] && z >= patch_.corner[1] && x < patch_.corner[0] + chunk_metres &&
           z < patch_.corner[1] + chunk_metres;
  }
  void place(uint32_t number, double x, double z, const Spot2& range, Random& luck, bool is_forced = false);
  const Sward* swardAt(const Spot& spot, double pick, double luck) const;

  const Patch& patch_;
  std::vector<Plant>& plants_;
  Random random_;
  Room crowns_;  // trees keep their distance from each other
  Room floor_;   // everything else only from trunks and from its own kind
};

void Gardener::place(uint32_t number, double x, double z, const Spot2& range, Random& luck, bool is_forced) {
  const Species& species = all_species[number];
  const double scale = range[0] + (range[1] - range[0]) * luck();
  const double radius = species.spacing * scale / 2;
  const bool fits = species.kind == Kind::tree
                        ? crowns_.fits({x, z, radius}) && floor_.fits({x, z, species.trunk * scale})
                        : floor_.fits({x, z, radius});
  if (!fits && !is_forced) return;
  const double y = species.floats ? patch_.spotAt(x, z).level : patch_.heightAt(x, z) - species.sink * scale;
  const int heading = int(luck() * 8);
  plants_.push_back({number, x, y, z, scale, heading, luck()});
  occupy(plants_.back());
}

// What a named place is known for comes before everything else. All chunks that it touches draw
// the same spots and keep their own.
void Gardener::setFeatures() {
  for (const Place* place : placesNear(patch_.corner, chunk_metres))
    for (size_t index = 0; index < place->features.size(); index++) {
      const Feature& feature = place->features[index];
      const uint32_t number = speciesNamed(feature.species);
      const double margin = roadside + all_species[number].trunk;
      const auto seedFor = [](double value) { return std::floor(value * 2147483648.0); };
      Random luck(seedFor(hash(int(place->at[0]), int(place->at[1]), 200 + int(index))));
      for (int k = 0; k < feature.count; k++) {
        Spot2 spot;
        switch (feature.shape) {
          case Shape::clump: spot = inClump(place->at, feature, k, luck); break;
          case Shape::behind: spot = behind(place->at, feature.from, margin); break;
          case Shape::around: {
            const double direction = feature.is_fixed ? double(k) / feature.count : luck();
            spot = around(place->at, feature, direction, luck);
          }
        }
        Random own(seedFor(luck()));
        if (!holds(spot[0], spot[1])) continue;
        const Spot here = patch_.spotAt(spot[0], spot[1]);
        if (here.above > -0.1 && here.road > margin) this->place(number, spot[0], spot[1], feature.scale, own, feature.is_fixed);
      }
    }
}

void Gardener::followRules() {
  struct Rule {
    const Growth* growth;
    size_t region;
    uint32_t species;
  };
  std::vector<Rule> rules;
  for (const size_t region : patch_.regions)
    for (const Growth& growth : regions[region].plants) rules.push_back({&growth, region, speciesNamed(growth.species)});
  // Trees choose their places first.
  std::ranges::stable_partition(rules, [](const Rule& rule) { return all_species[rule.species].kind == Kind::tree; });
  const auto nearby = placesNear(patch_.corner, chunk_metres);
  for (const auto& [growth, region, number] : rules) {
    const Species& species = all_species[number];
    const int salt = int(region) * 31 + int(species.name.size()) * 7 + species.name[0];
    const double tall = species.recipe.height > 0 ? species.recipe.height : shrub;
    const auto consider = [&](double x, double z) {
      const Spot spot = patch_.spotAt(x, z);
      if (growth->where != Where::roadside && spot.road < roadside + species.trunk) return;
      if (!species.light && std::ranges::any_of(nearby, [&](const Place* p) { return hidesPlace(p->at, x, z, tall); })) return;
      double chance = suits(*growth, spot) * shareOf(spot.regions, region);
      if (chance > 0 && growth->patch > 0) chance *= smooth(-0.05, 0.4, noise(x / growth->patch, z / growth->patch, salt));
      if (chance > 0 && random_() < chance) place(number, x, z, species.scale, random_);
    };
    if (growth->rows[0] > 0) {
      for (const auto& [x, z] : rowsAcross(patch_.corner, growth->rows)) consider(x, z);
      continue;
    }
    for (double tries = chunk_metres * chunk_metres / growth->each; tries > random_(); tries--) {
      const double x = patch_.corner[0] + random_() * chunk_metres;
      const double z = patch_.corner[1] + random_() * chunk_metres;
      consider(x, z);
    }
  }
}

// Overlapping turned tiles hide the seams. Tiles shrink toward bare ground.
void Gardener::layTurf() {
  static const uint32_t short_grass = speciesNamed(trodden);
  const auto first = [](double start) { return int(std::floor(start / turf_step)) - 1; };
  const auto last = [](double start) { return int(std::ceil((start + chunk_metres) / turf_step)) + 1; };
  for (int j = first(patch_.corner[1]); j <= last(patch_.corner[1]); j++)
    for (int i = first(patch_.corner[0]); i <= last(patch_.corner[0]); i++) {
      const auto luck = [&](int salt) { return hash(i, j, 100 + salt); };
      const double x = (i + 0.4 * luck(1)) * turf_step, z = (j + 0.4 * luck(2)) * turf_step;
      if (!holds(x, z)) continue;
      const Spot spot = patch_.spotAt(x, z);
      const Sward* sward = swardAt(spot, luck(3), luck(4));
      if (!sward) continue;
      const double room = smooth(1.25, 2.9, spot.road) * smooth(0.06, 0.24, spot.above) * smooth(0.75, 0.5, spot.slope);
      if (room < 0.1) continue;
      const double damp = dampnessAt(spot);
      // Along a path only short grass is left, in small tufts.
      const bool is_trodden = room < 0.3 + 0.25 * luck(8);
      const double lush = 0.5 + 0.5 * noise(x / 7.5, z / 7.5, 311);
      const uint32_t species = is_trodden ? short_grass : speciesNamed(grassAt(*sward, spot, damp, luck(9)));
      const double scale = (0.3 + 0.7 * room) * (0.78 + 0.22 * luck(5) + 0.2 * lush);
      // Dry ground turns yellow, and no two patches have quite the same green.
      const double tint = clamp(0.52 - 0.4 * damp + 0.3 * noise(x / 13, z / 13, 312) + 0.16 * luck(7));
      plants_.push_back({species, x, patch_.heightAt(x, z), z, scale, int(luck(6) * 8), tint});
    }
}

// What kind of sward covers a spot, or null where the ground is bare.
const Sward* Gardener::swardAt(const Spot& spot, double pick, double luck) const {
  size_t index = spot.regions[0].region;
  for (const auto& [region, weight] : spot.regions) {
    index = region;
    pick -= weight;
    if (pick < 0) break;
  }
  const Region& region = regions[index];
  const auto named = [](const std::string& name) { return name.empty() ? nullptr : &swardNamed(name); };
  if (spot.field) {
    if (spot.field->border < 1.6) return named(region.grass_open);
    if (spot.field->border <= 2.3) return nullptr;
    switch (spot.field->crop) {
      case Crop::wheat: return &swardNamed("wheat");
      case Crop::barley: return &swardNamed("barley");
      case Crop::hay: case Crop::orchard: return &swardNamed("meadow");
      case Crop::olives: case Crop::fallow: return &swardNamed("pasture");
      default: return nullptr;  // bare earth between the rows
    }
  }
  const bool is_shaded = luck > spot.open;
  if (clamp(std::fmod(luck * 1.7, 1)) > region.cover * (is_shaded ? 0.55 : 1)) return nullptr;
  return named(is_shaded ? region.grass_wood : region.grass_open);
}

}  // namespace

void Planter::plant(Place2 chunk, Planted& planted) const {
  Gardener gardener(*planted.patch, chunk, planted.plants);
  for (int dj = -1; dj <= 1; dj++)
    for (int di = -1; di <= 1; di++) {
      const Place2 other{chunk.first + di, chunk.second + dj};
      if (turnOf(other) >= turnOf(chunk)) continue;
      for (const Plant& plant : chunks_.at(other)->plants)
        if (all_species[plant.species].kind != Kind::grass) gardener.occupy(plant);
    }
  gardener.setFeatures();
  gardener.followRules();
  gardener.layTurf();
}

void Planter::grow(const std::vector<Place2>& wanted) {
  // Whoever is planted has to know the neighbours whose turn came before, and those have to know theirs.
  std::array<std::vector<Place2>, 4> turns;
  std::set<Place2> seen;
  const auto add = [&](auto&& self, Place2 chunk) -> void {
    if (chunks_.contains(chunk) || !seen.insert(chunk).second) return;
    turns[size_t(turnOf(chunk))].push_back(chunk);
    for (int dj = -1; dj <= 1; dj++)
      for (int di = -1; di <= 1; di++) {
        const Place2 other{chunk.first + di, chunk.second + dj};
        if (turnOf(other) < turnOf(chunk)) self(self, other);
      }
  };
  for (const Place2 chunk : wanted) add(add, chunk);
  std::vector<std::pair<Place2, Planted*>> fresh;
  for (const Place2 chunk : seen) fresh.emplace_back(chunk, (chunks_[chunk] = std::make_unique<Planted>()).get());
  std::for_each(std::execution::par, fresh.begin(), fresh.end(), [](auto& item) {
    item.second->patch = std::make_unique<Patch>(item.first.first, item.first.second);
  });
  for (const auto& turn : turns)
    std::for_each(std::execution::par, turn.begin(), turn.end(),
                  [this](Place2 chunk) { plant(chunk, *chunks_.at(chunk)); });
}

void Planter::forget(Place2 middle, int distance) {
  std::erase_if(chunks_, [&](const auto& item) {
    return std::abs(item.first.first - middle.first) > distance || std::abs(item.first.second - middle.second) > distance;
  });
}

}  // namespace game
