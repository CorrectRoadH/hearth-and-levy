#pragma once
#include "rts/rules.hpp"

namespace battle::rts {
enum class TownGoal : uint8_t { Auto, Food, Housing, Defence, Trade, Count };
// Keep the reason the leader gave at the start of the day even when
// restoring supplies has since resolved the shortage.
enum class GoalReason : uint8_t { Directed, Hunger, Danger, Shelter, Works, Trade, Watch, Reserve, Count };
enum class LeadershipStyle : uint8_t { Persuade, Reward, Compel, Entrust, Count };
enum class Penalty : uint8_t { Warning, Fine, Duty, Count };
enum class LeadershipOrder : uint8_t { Appoint, Goal, Style, Bonus, Tax, Penalty, Pardon, Count };

// In Entrust the player sets ceilings. A leader may ease taxes and
// advertise paid work but never order penalties on their own.
enum class BudgetReason : uint8_t { Steady, Payroll, Food, Threat, Behind, Trust, Complete, Count };
struct TownBudget {
  int rate = 0, bonus = 0, reserve = 0;
  BudgetReason reason = BudgetReason::Steady;
  bool operator==(const TownBudget &) const = default;
};

struct Leadership {
  int resident = 0, serial = 0;
  TownGoal goal = TownGoal::Auto, current = TownGoal::Auto;
  GoalReason reason = GoalReason::Directed;
  LeadershipStyle style = LeadershipStyle::Persuade;
  Penalty penalty = Penalty::Warning;
  int trust = 60, reward = 2, tax = 0;
  int target = 0, progress = 0, until = 0;
  int supporters = 0, refusals = 0, bonuses = 0, taxes = 0, fines = 0, duties = 0, completed = 0;
  TownBudget budget;
  bool entrusted() const { return resident && style == LeadershipStyle::Entrust; }
  int rate() const { return entrusted() ? budget.rate : tax; }
  // Available money is measured after securing the ordinary wage.
  int extraPay(int available) const {
    const int extra = entrusted() ? budget.bonus : style == LeadershipStyle::Reward ? reward : 0;
    return active() && available >= budget.reserve + extra ? extra : 0;
  }
  bool active() const { return resident && target && progress < target; }
  bool defenceOrder() const {
    return resident && current == TownGoal::Defence && reason == GoalReason::Directed;
  }
  bool operator==(const Leadership &) const = default;
};
// Household tax accrued in hundredths of a coin on pay and bonuses.
// Shopping, inheritance and escrow refunds never increase it.
struct Allegiance {
  static constexpr int discontent = 40;
  int trust = 60, levy = 0, nextCall = 0, duty = 0;
  // These are lifetime household receipts. They survive household
  // relocation and do not depend on the short town activity log.
  int taxes = 0, waived = 0, fines = 0, rewards = 0, refusals = 0, served = 0, pardoned = 0;
  bool unhappy() const { return trust < discontent; }
  bool operator==(const Allegiance &) const = default;
};
} // namespace battle::rts
