#pragma once
#include "rts/rules.hpp"

namespace battle::rts {
// The town posts one real need at a time. Serial identifies the offer, not
// an inventory item or the actor who may eventually take the contract.
enum class ErrandKind : uint8_t { None, Supply, Build, Repair, Escort, Count };
enum class ErrandStage : uint8_t { None, Offered, Active, Paid, Ended, Count };
struct Errand {
  ErrandKind kind = ErrandKind::None;
  ErrandStage stage = ErrandStage::None;
  Resource good = Resource::Food;
  int serial = 0, resident = 0, site = 0, goal = 0, progress = 0, reward = 0, until = 0;
  bool active() const { return stage == ErrandStage::Active; }
  int reserved() const { return active() ? reward : 0; }
  bool operator==(const Errand &) const = default;
};
} // namespace battle::rts
