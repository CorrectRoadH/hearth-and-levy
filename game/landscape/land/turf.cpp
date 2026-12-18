#include "land/turf.hpp"

namespace game {

constexpr double picky = 0.28;    // how far from its favourite ground a grass still does well
constexpr double patch = 4.6;     // metres from one patch to the next
constexpr double clannish = 3.4;  // how strongly a grass keeps to its patches

const Sward& swardNamed(std::string_view name) {
  static const std::vector<Sward> swards = {
      {"meadow",
       {{"ryegrass", 0.5, 1.3},
        {"dogstail", 0.35, 0.7},
        {"bent", 0.3, 0.7},
        {"yorkshirefog", 0.65, 0.8},
        {"redfescue", 0.12, 1.1},
        {"vernal", 0.45, 0.45},
        {"cocksfoot", 0.6, 0.35},
        {"hairgrass", 0.95, 1}}},
      {"lawn", {{"lawn", 0.5, 1}, {"clover", 0.6, 0.7}, {"dogstail", 0.35, 0.6}, {"redfescue", 0.15, 0.6}}},
      {"woodland", {{"falsebrome", 0.4, 1}, {"woodmelick", 0.3, 1}, {"woodsedge", 0.75, 0.9}}},
      {"alpine", {{"sheepsfescue", 0.2, 1}, {"matgrass", 0.35, 0.8}, {"wavyhairgrass", 0.5, 0.8}, {"bluemoorgrass", 0.75, 0.6}}},
      {"sedge", {{"sedge", 0.9, 1}, {"foxtail", 0.7, 0.9}, {"reedgrass", 1, 0.45}, {"yorkshirefog", 0.5, 0.5}}},
      {"tussock", {{"tussock", 0.4, 1}, {"sandfescue", 0.15, 1}, {"redfescue", 0.5, 0.5}}},
      {"pasture", {{"pasture", 0.2, 1}, {"oatgrass", 0.4, 0.7}, {"thatch", 0.6, 0.8}}},
      {"prairie", {{"prairie", 0.4, 1}, {"brome", 0.3, 0.9}, {"quaking", 0.2, 0.8}, {"yorkshirefog", 0.75, 0.6}}},
      {"wheat", {{"wheat", 0.5, 1}}},
      {"barley", {{"barley", 0.5, 1}}},
  };
  return *std::ranges::find(swards, name, &Sward::name);
}

double dampnessAt(const Spot& spot) {
  const double ground = 0.42 + 0.3 * noise(spot.x / 31, spot.z / 31, 301) + 0.18 * noise(spot.x / 9, spot.z / 9, 302);
  return clamp(ground + 0.5 * smooth(2.2, 0.2, spot.above) + 0.16 * (1 - spot.open) - 0.9 * smooth(0.05, 0.45, spot.slope));
}

const std::string& grassAt(const Sward& sward, const Spot& spot, double damp, double luck) {
  const auto& grasses = sward.grasses;
  std::vector<double> weights;
  double total = 0;
  for (size_t i = 0; i < grasses.size(); i++) {
    const auto& [name, likes, share] = grasses[i];
    const double off = (damp - likes) / picky;
    const int salt = 320 + int(i) * 7 + int(name.size());
    const double spread = noise(spot.x / patch, spot.z / patch, salt) +
                          0.5 * noise(spot.x / (patch * 0.37), spot.z / (patch * 0.37), salt + 3);
    weights.push_back(share * (0.04 + std::exp(-off * off)) * std::exp(clannish * spread));
    total += weights.back();
  }
  double rest = luck * total;
  for (size_t i = 0; i < grasses.size(); i++)
    if ((rest -= weights[i]) <= 0) return grasses[i].species;
  return grasses[0].species;
}

}  // namespace game
