#include "realm/flora.hpp"

#include <treegen/treegen.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <utility>

#include "base/check.hpp"
#include "land/species.hpp"

namespace game {

namespace {

// More of them would need several gigabytes while they work: the pictures of a tree are large.
const unsigned most_gardeners = 8;
// Texels per metre of the finer picture that a near camera sees.
constexpr float close_density = 340;

void check(tg_result result) {
  if (result != TG_OK) throw std::runtime_error(tg_last_error());
}

using RecipePointer = std::unique_ptr<tg_recipe, decltype(&tg_recipe_destroy)>;
using PlantPointer = std::unique_ptr<tg_plant, decltype(&tg_plant_destroy)>;

PlantPointer growPlant(const Species& species) {
  const Recipe& from = species.recipe;
  tg_recipe* made = nullptr;
  check(tg_recipe_create(from.species.c_str(), &made));
  const RecipePointer recipe(made, tg_recipe_destroy);
  const auto number = [&](const char* setting, double value) {
    if (value) check(tg_recipe_set_number(made, setting, value));
  };
  const auto text = [&](const char* setting, const std::string& value) {
    if (!value.empty()) check(tg_recipe_set_text(made, setting, value.c_str()));
  };
  const bool is_tree = species.kind == Kind::tree;
  text("detail", "closeup");
  number("resolution", is_tree ? 2048 : 1024);
  if (is_tree) {
    number("barkResolution", 2048);
    number("curveRes", 2);
    number("ringRes", 2);
  }
  number("seed", from.seed);
  number("height", from.height);
  number("width", from.width);
  number("depth", from.depth);
  number("autumn", from.autumn);
  number("lichen", from.lichen);
  text("habit", from.habit);
  text("leaf", from.leaf);
  text("tips", from.tips);
  tg_plant* plant = nullptr;
  check(tg_grow(made, &plant));
  return {plant, tg_plant_destroy};
}

PlantPointer growTurf(const Recipe& from) {
  tg_ground ground = TG_INIT(tg_ground);
  check(tg_ground_preset(from.species.c_str(), &ground));
  ground.quality = TG_TURF_FINE;
  ground.metres = 3;
  ground.seed = from.seed;
  const auto number = [](double& into, double value) {
    if (value) into = value;
  };
  number(ground.height, from.height);
  number(ground.width, from.width);
  number(ground.density, from.density);
  number(ground.bend, from.bend);
  number(ground.patchiness, from.patchiness);
  number(ground.dryness, from.dryness);
  if (!from.green.empty()) std::memcpy(ground.green, from.green.c_str(), sizeof ground.green);
  if (!from.tips.empty()) std::memcpy(ground.tips, from.tips.c_str(), sizeof ground.tips);
  tg_plant* plant = nullptr;
  check(tg_grow_turf(&ground, 1, &plant));
  return {plant, tg_plant_destroy};
}

iso_image imageOf(const tg_image& image) { return {image.texels, image.width, image.height, image.levels}; }

}  // namespace

Flora::Flora(iso_engine* engine) : engine_(engine), entries_(all_species.size()) {
  tg_set_threads_per_plant(1);
  const unsigned threads = std::clamp(std::thread::hardware_concurrency() / 2, 1u, most_gardeners);
  for (unsigned i = 0; i < threads; i++) gardeners_.emplace_back([this] { work(); });
}

Flora::~Flora() {
  {
    const std::scoped_lock lock(mutex_);
    ends_ = true;
  }
  wake_.notify_all();
  for (std::thread& gardener : gardeners_) gardener.join();
}

void Flora::sow(std::span<const uint32_t> species) {
  {
    const std::scoped_lock lock(mutex_);
    for (const uint32_t number : species)
      if (!std::exchange(entries_[number].is_sown, true)) waiting_.push_back(number);
  }
  wake_.notify_all();
}

iso_species Flora::ready(uint32_t species) {
  Entry& entry = entries_[species];
  const iso_species number = entry.number;
  if (entry.is_ready) return number;
  if (!number) {
    const std::scoped_lock lock(mutex_);
    if (!error_.empty()) throw std::runtime_error(error_);
    return 0;
  }
  const iso_result state = iso_species_state(engine_, number);
  if (state == ISO_ERROR_NOT_READY) return 0;
  game::check(state);
  entry.is_ready = true;
  return number;
}

void Flora::work() {
  for (;;) {
    uint32_t species;
    {
      std::unique_lock lock(mutex_);
      wake_.wait(lock, [&] { return ends_ || !waiting_.empty(); });
      if (ends_) return;
      species = waiting_.front();
      waiting_.pop_front();
    }
    try {
      grow(species);
    } catch (const std::exception& error) {
      const std::scoped_lock lock(mutex_);
      error_ = all_species[species].name + ": " + error.what();
    }
  }
}

void Flora::grow(uint32_t number) {
  const Species& species = all_species[number];
  const bool is_turf = species.kind == Kind::grass;
  const PlantPointer plant = is_turf ? growTurf(species.recipe) : growPlant(species);
  std::vector<iso_part> parts(tg_plant_part_count(plant.get()));
  for (uint32_t i = 0; i < parts.size(); i++) {
    tg_part part = TG_INIT(tg_part);
    check(tg_plant_part(plant.get(), i, &part));
    parts[i] = {part.positions, part.normals, part.uvs, part.colours, part.vertex_count, part.index_count, part.indices,
                imageOf(part.colour), imageOf(part.normal), imageOf(part.orm), part.is_leaf};
  }
  iso_species_desc desc = ISO_INIT(iso_species_desc);
  desc.name = species.name.c_str();
  desc.flags = (is_turf ? ISO_SPECIES_FOLLOWS_GROUND : 0) | (is_turf || species.light ? ISO_SPECIES_LIGHT : 0);
  desc.close_density = close_density;
  desc.parts = parts.data();
  desc.part_count = uint32_t(parts.size());
  iso_species made = 0;
  game::check(iso_species_add(engine_, &desc, &made));
  entries_[number].number = made;
}

}  // namespace game
