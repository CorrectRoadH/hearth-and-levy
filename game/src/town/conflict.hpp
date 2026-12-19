#pragma once
#include "rts/rules.hpp"

namespace battle::rts {
inline constexpr int warSupport = 60;
inline constexpr std::array warGoods{Resource::Food, Resource::Wood, Resource::Stone, Resource::Ore};
constexpr int warIndex(Resource g) {
  for (int i = 0; i < int(warGoods.size()); ++i)
    if (warGoods[i] == g)
      return i;
  return -1;
}
struct WarDemand {
  int required = 0, available = 0, arriving = 0;
  int support = 0, pressure = 0; // Households voting in favour, average sentiment out of 100.
  int shortage() const { return std::max(0, required - available - arriving); }
  bool majority(int families) const { return shortage() > 0 && support * 2 > families; }
  bool operator==(const WarDemand &) const = default;
};
enum class WarPolicy : uint8_t { Consult, Delegate, Defend, Count };
enum class WarOrder : uint8_t { Consult, Delegate, Defend, Approve, Recall, Settle, Count };
enum class WarStage : uint8_t {
  Peace,
  Shortage,
  Petition,
  Scout,
  Muster,
  March,
  Collect,
  Return,
  Recover,
  Count
};
enum class WarBlock : uint8_t {
  None,
  Consent,
  DefenceOnly,
  HomeThreat,
  Troops,
  Funds,
  Trade,
  NoTarget,
  Count
};
enum class WarOutcome : uint8_t {
  None,
  Relieved,
  Recalled,
  Alarm,
  Losses,
  Empty,
  Timeout,
  Captured,
  Treaty,
  Outnumbered,
  Count
};
struct WarNotice {
  Resource good = Resource::Count;
  int tick = 0, quantity = 0;
  int secondsLeft(int now) const {
    if (!tick || now < tick)
      return 0;
    return std::max(0, 18 - (now - tick) / tickRate);
  }
  bool operator==(const WarNotice &) const = default;
};
// The supplying town learns only when its own goods are handed over
// or returned. The envoys' route and eventual arrival stay private.
enum class Handover : uint8_t { Reserved, Collected, Refunded, Count };
struct Treaty {
  Resource good = Resource::Count;
  int quantity = 0, until = 0;
  Handover handover = Handover::Reserved;
  int secondsLeft(int now) const { return (std::max(0, until - now) + tickRate - 1) / tickRate; }
  bool operator==(const Treaty &) const = default;
};
struct WarCouncil {
  static constexpr int minimumForce = 2, marchPay = 2, carryLimit = 6, termsLimit = 2 * carryLimit;
  WarPolicy policy = WarPolicy::Consult;
  WarStage stage = WarStage::Peace;
  WarBlock block = WarBlock::None;
  WarOutcome outcome = WarOutcome::None;
  std::array<WarDemand, warGoods.size()> demand{};
  std::array<WarNotice, players> incoming{}; // Only declarations against this town.
  std::array<Treaty, players> treaties{}; // Last terms supplied to each rival.
  Resource reason = Resource::Count;
  int rival = -1;
  Kind site = Kind::Count;
  Point objective{};
  int serial = 0, since = 0, until = 0;
  bool approved = false;
  int ready = 0, reserve = 0, sent = 0, away = 0, carried = 0, delivered = 0;
  // Last defenders seen at this store and estimated force needed.
  int observed = -1, minimum = minimumForce;
  int pledged = 0; // Agreed goods held at the defending store until collection.
  int declarations = 0;
  const WarDemand *cause() const {
    int index = warIndex(reason);
    return index < 0 ? nullptr : &demand[index];
  }
  bool active() const { return stage >= WarStage::Scout && stage <= WarStage::Return; }
  bool declared() const { return stage == WarStage::Muster || stage == WarStage::March; }
  bool threatened() const {
    for (auto &n : incoming)
      if (n.tick)
        return true;
    return false;
  }
  bool mobilising() const {
    return threatened() || declared() || stage == WarStage::Scout ||
           (stage == WarStage::Petition && (approved || policy == WarPolicy::Delegate));
  }
  bool operator==(const WarCouncil &) const = default;
};
} // namespace battle::rts
