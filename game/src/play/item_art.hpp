#pragma once
#include "town/ledger.hpp"

namespace battle::rts::portraits {
// Same indexing as tools/art/inventory.py. Garment cut indices are local to a fit and slot.
constexpr int garment(people::Slot slot, const people::Style &style) {
  return (2 + 12 * int(style.fit) + 3 * int(slot) + style.cut) * 28 + 7 * int(style.pattern) +
         int(style.dye);
}
constexpr int skill(Skill s) {
  return 44 + int(s);
}
constexpr int provisions = 52, seed = 53, cart = 54;
inline std::string_view purpose(Resource good) {
  using namespace std::literals;
  return std::array{
      "Meals for residents"sv,       "Building and firewood"sv,     "Masonry and defences"sv,
      "Household money"sv,           "Refine at the smithy"sv,      "One-handed sidearm"sv,
      "Spin and weave into cloth"sv, "Cut and sew at the tailor"sv, "Cure in a tannery"sv,
      "Boots and fine legwear"sv,    "Colour and pattern"sv,        "Seed or cook into meals"sv,
      "Seed or cook into meals"sv,   "Seed or cook into meals"sv,
      "Two-handed reach weapon"sv,     "Ranged weapon"sv,  "Blocks frontal attacks"sv,
      "Light hide protection"sv,      "Quilted linen protection"sv,
      "Linked iron rings"sv,          "Heavy fitted harness"sv, "Cook at the hall"sv,
      "One-handed wooden club"sv,    "Thrown by hand"sv,
      "Fitted headwear"sv, "Fitted shirts"sv, "Fitted legwear"sv, "Fitted footwear"sv}[int(good)];
}
} // namespace battle::rts::portraits
