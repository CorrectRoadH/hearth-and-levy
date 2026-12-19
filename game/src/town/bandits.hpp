#pragma once
#include "ledger.hpp"

namespace battle::rts {
struct Bandits {
  struct Outlaw {
    Resident person;
    int origin = -1, joined = 0, restUntil = 0, retreatUntil = 0, taking = 0;
    bool arrived = false;
  };
  struct Band {
    Point site{}, road{}, objective{};
    int camp = 0, nextRaid = 0, returnBy = 0, nextSearch = 0, route = 0, searched = 0;
    std::vector<Outlaw> people;
    Inventory loot;
  };
  std::array<Band, bandCount> groups;
  uint64_t digest(uint64_t value) const;
};
} // namespace battle::rts
