#include "community.hpp"
#include <format>

namespace battle::rts {
using enum Kind;

// An advance is paid for outright from the public stores. The masters of the
// workshop try it out beside their daily work, so no shift leaves the fields.
// World::produce counts the time down and reports the end.
std::string Community::study(int player, const Command& c) {
  auto& side = w.sides[player];
  auto& t = towns[player];
  if (!c.ids.empty() || c.value >= techs || c.target > 1)
    return "Choose what to research.";
  const auto what = Tech(c.value);
  const auto& plan = research(what);
  const uint32_t bit = 1u << c.value;
  const int whole = plan.seconds * tickRate;
  if (c.target) {
    for (int id : w.structures) {
      auto& b = w.objects[id];
      if (!b.alive() || b.owner != player)
        continue;
      auto item = std::ranges::find(b.queue, what, &Product::upgrade);
      if (item == b.queue.end())
        continue;
      // What has not been used up yet returns to the stores.
      for (int i = 0; i < 4; ++i)
        if (const int left = (plan.cost[i] * item->remaining + whole / 2) / whole) {
          side.stock[i] += left;
          t.record(w.tick, Entry::Refunded, Resource(i), left);
        }
      b.queue.erase(item);
      side.pending &= ~bit;
      prices(player, t, nextProject(player, t));
      return {};
    }
    return "This is not being researched.";
  }
  if (side.has(what))
    return std::format("{} is already known.", plan.name);
  if (side.pending & bit)
    return std::format("{} is already being researched.", plan.name);
  if (needsCharter(what) && !side.has(Tech::Town))
    return "Research the town charter first.";
  // Several workshops of one kind share the work. A free one comes first.
  int site = 0;
  for (int id : w.structures) {
    const auto& b = w.objects[id];
    if (b.kind != plan.site || b.owner != player || !b.alive() || !b.complete())
      continue;
    if (!site || b.queue.size() < w.objects[site].queue.size())
      site = id;
  }
  if (!site)
    return std::format("{} needs this building: {}.", plan.name, name(plan.site, w.faction(player)));
  if (!side.canPay(plan.cost))
    return "Requires " + price(plan.cost) + ".";
  side.pay(plan.cost);
  for (int i = 0; i < 4; ++i)
    if (plan.cost[i])
      t.record(w.tick, Entry::Materials, Resource(i), plan.cost[i]);
  w.objects[site].queue.push_back({Count, what, whole});
  side.pending |= bit;
  prices(player, t, nextProject(player, t));
  return {};
}

// Called once a second. A council that governs itself studies one thing at a
// time, after its people are housed and with enough left for wages and meals.
void Community::improve(int player, TownView& t) {
  auto& side = w.sides[player];
  if (const auto fresh = side.upgrades & ~learnt[player]) {
    learnt[player] = side.upgrades;
    if (fresh & 1u << int(Tech::Town)) {
      for (auto& f : t.families)
        f.civic.trust = std::min(100, f.civic.trust + 6);
      pollFamilies(t);
    }
  }
  const auto& seat = w.config.slots[player];
  if (!seat.delegated() || side.pending || w.tick % (day / 6))
    return;
  const int opening = seat.seat == Seat::Easy ? 9 : seat.seat == Seat::Hard ? 3 : 5;
  const int adults = int(t.adults.size());
  if (w.tick < opening * day || !t.plans.empty() || t.hungryHomes() * 4 > int(t.families.size()) ||
      savesForRam(player, t))
    return;
  using enum Tech;
  constexpr Tech civil[]{Harvest, Saw, Tech::Town, Caravan, Masonry, Fletching, Blades, Armour};
  constexpr Tech martial[]{Saw, Tech::Town, Blades, Fletching, Armour, Harvest, Masonry, Caravan};
  const bool fighting = seat.raiders() || t.war.mobilising() || t.watch.alert(w.tick);
  for (const auto what : fighting ? martial : civil) {
    if (side.has(what) || (needsCharter(what) && !side.has(Tech::Town)))
      continue;
    const auto& cost = research(what).cost;
    const auto& goal = t.market.goal;
    if (side.stock[1] - cost[1] < (cost[1] ? 12 + adults / 2 : 0) || side.stock[2] - cost[2] < (cost[2] ? goal[Resource::Stone] / 2 : 0) ||
        side.stock[3] - cost[3] < goal[Resource::Gold] + 2 * adults)
      continue;
    if (study(player, {Verb::Research, int(what)}).empty())
      return;
  }
}

// Newly armed people walk to the flag by themselves and then hold there.
void Community::gatherAtFlag(Object& u) {
  const auto& side = w.sides[u.owner];
  if (!side.rallied || u.controlled() || u.inside)
    return;
  const Point place = w.nearby(side.rally, .9f, u.id);
  if (distance(u.p, side.rally) > 4.f && w.nav.clear(place))
    w.issue(u, {Task::Move, 0, place});
}
} // namespace battle::rts
