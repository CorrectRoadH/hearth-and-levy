#include "community.hpp"

namespace battle::rts {
using enum Resource;
namespace {

// A family's spare meals cannot feed another household until a delivery
// is agreed. Count the shortfall separately for each home before adding
// up what the town would have to supply.
int missing(const Provision &supply, int need) {
  return std::max(0, need - supply.stored - supply.personal - supply.incoming);
}

} // namespace

void Community::deliberate(int player, TownView &t, Kind project, const Inventory &arriving) {
  const auto &side = w.sides[player];
  const auto homes = t.provisions(w);
  Inventory need;
  for (size_t i = 0; i < homes.size(); ++i) {
    const auto &f = t.families[i];
    need[Food] += missing(homes[i].meals, 2 * homes[i].people);
    if (f.house)
      need[Wood] += missing(homes[i].fuel, fuelCost(w.objects[f.house].kind));
  }

  // A funded foundation, desired market reserve or unused training yard
  // has no claim. Only the next project and unfilled jobs need materials.
  if (project != Kind::Count) {
    const auto cost = t.plans.empty() ? spec(project).cost : t.plans.front().cost();
    need[Wood] += cost[1];
    need[Stone] += cost[2];
  }
  const auto watch = t.watchReport(w, player);
  if (watch.eligible) {
    if (w.count(player, Kind::Range))
      need[Wood] += bowTimber * std::max(0,std::min(watch.eligible,watch.archers.vacancies())-t.armoury[Bow]-arriving[Bow]);
    if (w.count(player, Kind::Forge)) {
      int blades=std::max(0,std::min(watch.guards.vacancies(),watch.eligible)-
                            t.armoury[Sword]-t.armoury[WarSpear]-arriving[Sword]-arriving[WarSpear]);
      need[Wood]+=blades*2;
      need[Ore]=blades*4;
    }
  }

  // An active collection contract normally counts towards supply. After
  // a full day without covering the bill, distinguish goods actually on
  // their way from uncut trees or an unreachable seam on the map.
  Inventory uncollected;
  for (const auto &r : t.adults) {
    const auto &a = r.agreement;
    if (a.publicWork() && harvest(r.job) && a.stage == Delivery::Work)
      uncollected[a.good] += std::max(0, a.quota - std::max(w.objects[r.id].load, int(a.share)));
  }
  for (size_t i = 0; i < warGoods.size(); ++i) {
    const Resource good = warGoods[i];
    auto &d = t.war.demand[i];
    d = {need[good], t.balance(side, good), arriving[good]};
    int &since = stalledSince[player][i];
    if (d.available + d.arriving - uncollected[good] >= d.required)
      since = 0;
    else if (!since)
      since = w.tick;
    const bool overdue = since && w.tick - since >= day;
    if (overdue)
      d.arriving -= uncollected[good];
    const int gap = d.shortage();
    const bool local = gap && !overdue && (wildSource(player, side.capital, gathering(good), 33) ||
                                           (good == Food && cookFrom(t, side.stock[1] > 0) != Count));
    const bool stalled = gap && !local && gap * 3 >= d.required;
    for (size_t j = 0; j < homes.size(); ++j) {
      auto &f = t.families[j];
      const auto &home = homes[j];
      int meals = good == Food ? missing(home.meals, home.people) : 0;
      int fuel = good == Wood && f.house ? missing(home.fuel, fuelCost(w.objects[f.house].kind)) : 0;
      // A supply bottleneck can affect everyone. A missed meal or a cold
      // hearth also matters to that family when gathering has yet to help.
      int hardship = meals ? f.hunger : fuel ? f.cold : 0;
      int change = -4;
      if (gap && home.people && (stalled || hardship)) {
        change = 1 + std::min(2, hardship);
        // Hunger outlasts one shopping trip. Missing consecutive mealtimes
        // brings a food petition forward even on a busy construction day.
        if(good==Food&&hardship>=2&&!d.arriving)change+=std::min(3,hardship-1);
        // A blocked supply line prompts a faster petition. A local source
        // or funded delivery still gives the ordinary economy first call.
        if (w.config.slots[player].raiders() && stalled && !d.arriving)
          ++change;
        if (meals || fuel || (good == Wood && !f.house) || f.memory > 25)
          ++change;
        if (f.policy.trade != Shopping::Closed && (meals + fuel) * t.market.price[good] > f.coins)
          ++change;
      }
      auto &vote = f.grievance[i];
      vote = uint8_t(std::clamp(int(vote) + change, 0, 100));
      d.pressure += vote;
      d.support += vote >= warSupport;
    }
    d.pressure /= std::max(1, int(homes.size()));
  }

  // Nobody at home goes without for this. The council wants a neighbour's
  // stores and the households follow. One march is about one kind of goods.
  auto &c = t.war;
  int &coveted = reports[player].coveted;
  coveted = -1;
  if (!covets(player, t))
    return;
  const bool chosen = c.stage >= WarStage::Petition && warIndex(c.reason) > 0;
  const int i = chosen ? warIndex(c.reason) : warIndex((c.declarations + player) % 2 ? Stone : Wood);
  auto &d = c.demand[i];
  if (!d.shortage())
    coveted = i;
  d.required = std::max(d.required, d.available + d.arriving + Ambition::spoils);
  d.support = int(homes.size());
  d.pressure = 100;
}

bool Community::covets(int player, const TownView &t) const {
  const auto &slot = w.config.slots[player];
  // Scarce timber and ore already set the Frontier's towns against each other.
  if (!slot.bot() || w.config.map == Map::Frontier || t.families.empty())
    return false;
  // Hunger keeps the council from starting a war. A march under way goes on
  // until half of the homes go without.
  const auto &c = t.war;
  const auto plan = ambition(slot.seat);
  const int rested = std::max(plan.raids * day, reports[player].restUntil);
  if (w.tick < rested || t.hungryHomes() * (c.stage >= WarStage::Petition ? 2 : 4) > int(t.families.size()))
    return false;
  // Before a storm the council stops raiding and gathers its soldiers. When too
  // few come forward it settles for another raid.
  const int gathered = c.ready - c.reserve + (ramOf(player) ? Ambition::ramCrew : 0);
  if (plan.storms && w.tick >= (plan.storms - Ambition::drills) * day && c.stage < WarStage::Scout &&
      gathered < plan.escort && w.tick < rested + Ambition::patience * day)
    return false;
  for (int other = 0; other < players; ++other)
    if (w.sides[other].defeated < 0 && w.config.slots[other].active() && w.enemy(player, other))
      return true;
  return false;
}
} // namespace battle::rts
