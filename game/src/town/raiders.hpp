#pragma once
#include "conflict.hpp"

namespace battle::rts::raiders {
// These are rival AI preferences. Cost, eligibility, the household vote
// and the normal reserve and recall rules are shared with every town.
constexpr int guards(int adults) {
  return std::min(adults / 3, std::max(3, (adults + 4) / 5));
}

constexpr int archers(int adults) {
  return std::max(1, adults / 16);
}

// Only known sites are compared. An exposed depot is worth a detour,
// especially when the alternative is a well-defended trading town.
constexpr float preference(Kind site, int observed) {
  return (site == Kind::Depot ? 14.f : 0.f) - 4.f * observed;
}

// An expedition to collect a few goods need not empty the garrison.
// Always provide the assessed fighting strength first, then carriers.
constexpr int expedition(int minimum, int shortage) {
  return minimum + (shortage + WarCouncil::carryLimit - 1) / WarCouncil::carryLimit;
}
} // namespace battle::rts::raiders
