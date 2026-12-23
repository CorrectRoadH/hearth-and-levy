#include "community.hpp"
namespace battle::rts {
using enum Resource;

std::string Community::tradeOffice(int player, const Command &c) {
  auto &t = towns[player];
  auto &office = t.market.office;
  if (!c.ids.empty() || c.value >= int(TradeOrder::Count))
    return "Choose a trade order.";
  if (TradeOrder(c.value) == TradeOrder::Appoint) {
    if (c.target) {
      auto *r = t.find(c.target);
      if (!r || !w.valid(r->id) || w.objects[r->id].owner != player)
        return "Choose a resident of this town.";
      if (military(w.objects[r->id].kind) || r->agreement.training() ||
          (r->choice != Job::Auto && r->choice != Job::Trade))
        return "Release the resident from their current role first.";
    }
    office.resident = c.target;
  } else {
    if (c.target >= int(TradePolicy::Count))
      return "Choose Economy, Tax or Defence.";
    auto &policy = TradeOrder(c.value) == TradeOrder::Domestic ? office.domestic : office.foreign;
    policy = TradePolicy(c.target);
  }
  prices(player, t, nextProject(player, t));
  return {};
}

TradeRequest Community::guidedTrade(int player, const TownView &t, int purse) const {
  const auto &m = t.market;
  const auto &side = w.sides[player];
  const bool defence = m.office.abroad(TradePolicy::Defence);
  auto buy = [&](Resource good, int need) -> TradeRequest {
    return purchase(player, t, good, need, purse);
  };
  // An immediate food shortfall takes precedence under all three policies.
  if (side.stock[0] < int(t.adults.size())) {
    auto order = buy(Food, m.wanted[Food]);
    if (order.quantity)
      return order;
  }
  if (m.office.abroad(TradePolicy::Tax)) {
    int income = 0;
    TradeRequest best;
    for (auto g : goods) {
      if (m.wanted[g] || armament(g))
        continue;
      // Treasury exports come from physical public surplus only. Never
      // include a household's offer, a pending delivery or reserved seed.
      int keep = m.goal[g];
      if (g == Food)
        keep = std::max(keep, int(t.adults.size()) * 4);
      if (g == Wood)
        keep = std::max(keep, 155);
      if (crop(g))
        keep = std::max(keep, 8);
      if (g == Fish)
        keep = std::max(keep, fishForMeals(m.wanted[Food], side.stock[1]));
      if (!t.plans.empty() && (g == Wood || g == Stone))
        keep = std::max(keep, t.plans.front().cost()[int(g)]);
      int price = post.quote(g, false);
      int units = std::min({side.cartLoad(), t.balance(side, g) - keep, post.stock[Gold] / price});
      if (units * price <= std::max(3, income))
        continue;
      best = {g, units, false};
      income = units * price;
    }
    return best;
  }
  if (defence) {
    auto strength = t.watchReport(w, player);
    if(strength.archers.vacancies())if(auto bows=buy(Bow,std::min(4,m.wanted[Bow]));bows.quantity)
      return bows;
    int shortfall = std::max(3, strength.guards.vacancies()) - t.armoury[Sword]-t.armoury[WarSpear];
    if (auto order = buy(Sword, std::min(4, shortfall)); order.quantity)
      return order;
    if (auto order = buy(Stone, std::min(side.cartLoad(), m.wanted[Stone])); order.quantity)
      return order;
    if (auto order = buy(Ore, std::min(12, m.wanted[Ore])); order.quantity && w.count(player, Kind::Forge))
      return order;
  }
  // Select a discovered supplier for a real shortfall before falling
  // back to the regular post's bulk purchases and sales.
  for (auto g : goods) {
    if (!m.wanted[g])
      continue;
    auto order = buy(g, m.wanted[g]);
    if (order.partner >= 0)
      return order;
  }
  return {};
}
} // namespace battle::rts
