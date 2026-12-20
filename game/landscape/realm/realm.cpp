#include "realm/realm.hpp"

#include <treegen/treegen.h>

#include <algorithm>
#include <cstring>
#include <execution>
#include <set>
#include <stdexcept>

#include "base/check.hpp"

namespace game {

namespace {

constexpr double slack = 20;     // metres that someone may stray from the middle of the window
constexpr int grow_ahead = 4;    // chunks beyond the window in which species start to grow
constexpr int remembered = 14;   // chunks around the middle that stay planted
constexpr uint32_t soil_texels = 1024;

// The soils in the order of `Layer`, as TreeGen makes them.
constexpr struct {
  const char *preset, *soil;
  double seed;
  const char *green, *tips;
} soils[] = {
    {"meadow", nullptr, 0, "#48592c", "#758446"},
    {"woodland"}, {"dirt"},           {"dirt", "gravel", 12}, {"dirt", "sand", 31},
    {"dirt", "mud", 8}, {"pasture", "loam", 17, "#6a6839", "#a29157"}, {"alpine", nullptr, 23},
};
static_assert(std::size(soils) == layer_count && layer_count == ISO_SOILS);

struct SoilPictures {
  std::vector<uint8_t> albedo, normal;
};

SoilPictures paintSoil(size_t layer) {
  const auto& from = soils[layer];
  const auto check = [](tg_result result) {
    if (result != TG_OK) throw std::runtime_error(tg_last_error());
  };
  tg_ground ground = TG_INIT(tg_ground);
  check(tg_ground_preset(from.preset, &ground));
  if (from.seed) ground.seed = from.seed;
  if (from.soil) std::strncpy(ground.soil, from.soil, sizeof ground.soil - 1);
  ground.quality = TG_TURF_FINE;
  if (layer == size_t(Layer::dry)) {
    ground.dryness = .46;
    ground.patchiness = .39;
  }
  if (from.green) {
    std::memcpy(ground.green, from.green, sizeof ground.green);
    std::memcpy(ground.tips, from.tips, sizeof ground.tips);
  }
  tg_plant* made = nullptr;
  check(tg_paint_soil(&ground, soil_texels, &made));
  const std::unique_ptr<tg_plant, decltype(&tg_plant_destroy)> soil(made, tg_plant_destroy);
  tg_part part = TG_INIT(tg_part);
  check(tg_plant_part(made, 0, &part));
  const size_t bytes = size_t(soil_texels) * soil_texels * 4;
  SoilPictures pictures{{part.colour.texels, part.colour.texels + bytes}, {part.normal.texels, part.normal.texels + bytes}};
  // Relief sharpens the border between two soils.
  for (size_t i = 3; i < bytes; i += 4) {
    pictures.albedo[i] = part.orm.texels[i];
    pictures.normal[i] = part.orm.texels[i - 2];
  }
  return pictures;
}

iso_engine* withWorld(iso_engine* engine) {
  std::array<SoilPictures, layer_count> pictures;
  std::for_each(std::execution::par, pictures.begin(), pictures.end(),
                [&](SoilPictures& picture) { picture = paintSoil(size_t(&picture - pictures.data())); });
  std::array<iso_soil, layer_count> list;
  for (size_t i = 0; i < layer_count; i++)
    list[i] = {{pictures[i].albedo.data(), soil_texels, soil_texels, 0}, {pictures[i].normal.data(), soil_texels, soil_texels, 0}};
  iso_world_desc world = ISO_INIT(iso_world_desc);
  world.soils = list.data();
  world.soil_count = uint32_t(list.size());
  // Clear water over a light bed: red fades within a metre, green reaches deepest. `tint` is the colour of what floats
  // in it, which takes over where the bed can no longer be seen.
  std::ranges::copy(std::array{1.25f, 0.46f, 0.5f}, world.absorption);
  std::ranges::copy(std::array{0.0022f, 0.0105f, 0.0125f}, world.tint);
  world.reflectivity = 2.2f;  // 1 is physical. From this high up that looks too dim
  world.ripple = 0.105f;
  check(iso_world_create(engine, &world));
  return engine;
}

Place2 originFor(double x, double z) {
  const auto first = [](double metres) { return int(std::floor(metres / chunk_metres + 0.5)) - ISO_WINDOW_CHUNKS / 2; };
  return {first(x), first(z)};
}

// All chunks of a window, with a border of so many more around it.
std::vector<Place2> windowAt(Place2 origin, int border) {
  std::vector<Place2> chunks;
  for (int j = -border; j < ISO_WINDOW_CHUNKS + border; j++)
    for (int i = -border; i < ISO_WINDOW_CHUNKS + border; i++) chunks.push_back({origin.first + i, origin.second + j});
  return chunks;
}

bool isInside(Place2 origin, Place2 chunk, int border = 0) {
  const auto holds = [&](int k) { return k >= -border && k < ISO_WINDOW_CHUNKS + border; };
  return holds(chunk.first - origin.first) && holds(chunk.second - origin.second);
}

}  // namespace

iso_engine* createLandscape(iso_engine* engine) { return withWorld(engine); }

Realm::Realm(iso_engine* engine) : engine_(createLandscape(engine)), flora_(engine) {}

Realm::Survey Realm::look(Place2 origin, std::optional<Place2> shown) {
  planter_.forget({origin.first + ISO_WINDOW_CHUNKS / 2, origin.second + ISO_WINDOW_CHUNKS / 2}, remembered);
  const std::vector<Place2> all = windowAt(origin, grow_ahead);
  planter_.grow(all);
  Survey survey{.origin = origin};
  std::set<uint32_t> here, ahead;
  for (const Place2 chunk : all) {
    // Crowns reach into the window from the chunks right next to it.
    auto& species = isInside(origin, chunk, 1) ? here : ahead;
    for (const Plant& plant : planter_.at(chunk).plants) species.insert(plant.species);
    if (isInside(origin, chunk) && !(shown && isInside(*shown, chunk))) survey.grounds[chunk];
  }
  std::for_each(std::execution::par, survey.grounds.begin(), survey.grounds.end(),
                [&](auto& item) { planter_.at(item.first).patch->paint(item.second.heights, item.second.soil); });
  // Trees come first, because they take longest.
  const auto ordered = [](const std::set<uint32_t>& species) {
    std::vector<uint32_t> list(species.begin(), species.end());
    std::ranges::stable_partition(list, [](uint32_t number) { return all_species[number].kind == Kind::tree; });
    return list;
  };
  survey.here = ordered(here);
  survey.ahead = ordered(ahead);
  return survey;
}

bool Realm::follow(double x, double z) {
  if (coming_.valid()) {
    if (coming_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return shown_.has_value();
    survey_ = coming_.get();
    flora_.sow(survey_->here);
    flora_.sow(survey_->ahead);
  }
  const Place2 wanted = originFor(x, z);
  if (shown_ == wanted) return true;
  if (!survey_ || survey_->origin != wanted) {
    coming_ = std::async(std::launch::async, [this, wanted] { return look(wanted, shown_); });
    return shown_.has_value();
  }
  const auto hasStrayed = [&](double metres, int first) { return std::abs(metres - (first + ISO_WINDOW_CHUNKS / 2) * chunk_metres) > slack; };
  if (!shown_ || hasStrayed(x, shown_->first) || hasStrayed(z, shown_->second)) bring();
  return shown_.has_value();
}

// Shows the land of the survey, all at once and only when everything on it has grown.
void Realm::bring() {
  const auto ready = std::ranges::count_if(survey_->here, [&](uint32_t species) { return flora_.ready(species) != 0; });
  progress_ = double(ready) / double(std::max<size_t>(1, survey_->here.size()));
  if (size_t(ready) < survey_->here.size()) return;
  const Place2 origin = survey_->origin;
  std::map<Place2, std::vector<iso_plant>> plants;
  for (const auto& [chunk, ground] : survey_->grounds)
    for (int dj = -1; dj <= 1; dj++)
      for (int di = -1; di <= 1; di++) {
        auto [place, is_new] = plants.try_emplace({chunk.first + di, chunk.second + dj});
        if (!is_new) continue;
        for (const Plant& plant : planter_.at(place->first).plants)
          place->second.push_back({float(plant.x), float(plant.y), float(plant.z), float(plant.scale), flora_.ready(plant.species),
                                   uint32_t(plant.heading), float(plant.tint)});
      }
  std::vector<iso_chunk> chunks;
  std::vector<std::vector<iso_plant>> around(survey_->grounds.size());
  for (const auto& [chunk, ground] : survey_->grounds) {
    auto& neighbours = around[chunks.size()];
    for (int dj = -1; dj <= 1; dj++)
      for (int di = -1; di <= 1; di++)
        if (di || dj) neighbours.append_range(plants.at({chunk.first + di, chunk.second + dj}));
    const auto& own = plants.at(chunk);
    chunks.push_back({chunk.first, chunk.second, ground.heights.data(), ground.soil.data(), own.data(), uint32_t(own.size()),
                      neighbours.data(), uint32_t(neighbours.size())});
  }
  check(iso_window_show(engine_, origin.first, origin.second, chunks.data(), uint32_t(chunks.size())));
  shown_ = origin;
  survey_->grounds.clear();
}

}  // namespace game
