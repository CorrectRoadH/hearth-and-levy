#include "community.hpp"

namespace battle::rts {
using enum Resource;
std::vector<HouseholdStock> TownView::provisions(const World &w) const {
  std::vector<HouseholdStock> result(families.size());
  for (size_t i = 0; i < families.size(); ++i) {
    auto &f = families[i];
    auto &state = result[i];
    state.people = int(f.children.size());
    state.held = f.held + f.clothingHeld;
    state.meals.stored = f.pantry;
    state.fuel.stored = f.firewood;
    if (auto *home = chest(f.house)) {
      state.meals.stored += home->stock[Food];
      state.fuel.stored += home->stock[Wood];
      if (w.valid(f.house))
        state.fuel.goal = f.policy.fuel * fuelCost(w.objects[f.house].kind);
    }
  }
  for (auto &r : adults) {
    auto &state = result[r.family];
    ++state.people;
    state.meals.personal += r.possessions[Food];
    state.fuel.personal += r.possessions[Wood];
    auto &a = r.agreement;
    if (a.client) {
      if (auto *buyer = household(a.client))
        result[buyer - families.data()].forGood(a.good).incoming += a.quota;
    }
    auto &v = r.visit;
    if (!v.active())
      continue;
    auto *buyer = v.buyer ? household(v.buyer) : &families[r.family];
    if (!buyer)
      continue;
    auto &destination = result[buyer - families.data()];
    if (v.action != Allocation::Sell)
      destination.held += v.payment;
    if (v.good != Food && v.good != Wood)
      continue;
    switch (v.action) {
    case Allocation::ProvisionHome:
    case Allocation::StockPantry:
    case Allocation::Deposit:
    case Allocation::Restock:
    case Allocation::Neighbour:
      destination.forGood(v.good).incoming += v.quantity;
      break;
    default:
      break;
    }
  }
  for (size_t i = 0; i < families.size(); ++i)
    result[i].meals.goal = result[i].people * families[i].policy.meals;
  return result;
}

std::string Community::houseRule(int player, const Command &c) {
  auto &t = towns[player];
  auto it = std::ranges::lower_bound(t.families, c.serial, {}, &Family::id);
  if (c.ids.size() != 1 || it == t.families.end() || it->id != c.serial || !w.valid(it->house) ||
      it->house != c.ids.front() || w.objects[it->house].owner != player)
    return "Select the family's current house.";
  if (c.value >= int(HouseRule::Count))
    return "Unknown household setting.";
  auto proposed = it->policy;
  switch (HouseRule(c.value)) {
  case HouseRule::Meals:
    proposed.meals = c.target;
    break;
  case HouseRule::Fuel:
    proposed.fuel = c.target;
    break;
  case HouseRule::Savings:
    proposed.savings = c.target;
    break;
  case HouseRule::Trade:
    if (c.target >= int(Shopping::Count))
      return "Unknown trading preference.";
    proposed.trade = Shopping(c.target);
    break;
  default:
    return "Unknown household setting.";
  }
  if (!proposed.valid())
    return "Outside the household's limits.";
  it->policy = proposed;
  prices(player, t, nextProject(player, t));
  return {};
}

// Mealtimes spend food already at home. Neither a market quote nor a
// reservation in somebody else's hands can feed the household.
void Community::feed(int, TownView &t) {
  std::vector<int> mouths(t.families.size());
  std::vector<int> first(t.families.size(), -1);
  for (int i = 0; i < int(t.adults.size()); ++i) {
    auto &r = t.adults[i];
    ++mouths[r.family];
    if (first[r.family] < 0)
      first[r.family] = i;
  }
  for (int i = 0; i < int(t.families.size()); ++i) {
    auto &f = t.families[i];
    int count = mouths[i] + int(f.children.size());
    if (!count)
      continue;
    int heat = f.house && w.tick % day == 0 ? fuelCost(w.objects[f.house].kind) : 0;
    auto draw = [](int &from, int &need) {
      int units = std::min(need, from);
      need -= units;
      from -= units;
    };
    int missing = count, unheated = heat;
    draw(f.pantry, missing);
    draw(f.firewood, unheated);
    if (auto *box = t.chest(f.house)) {
      draw(box->stock[Food], missing);
      draw(box->stock[Wood], unheated);
    }
    // A traveller can eat their own meal. Sharing with others and using
    // carried wood in the hearth requires being back at home.
    for (auto &person : t.adults)
      if (person.family == i) {
        auto &u = w.objects[person.id];
        if (f.house && u.inside == f.house) {
          draw(person.possessions[Food], missing);
          draw(person.possessions[Wood], unheated);
        } else if (missing && person.possessions[Food]) {
          --missing;
          --person.possessions[Food];
        }
      }
    if (heat) {
      f.cold = unheated ? std::min(3, f.cold + 1) : 0;
      if (first[i] >= 0 && unheated < heat)
        t.log(w.tick, t.adults[first[i]], Entry::Consumed, Wood, heat - unheated);
    }
    f.hunger = std::clamp(f.hunger + (missing ? 1 : -1), 0, 8);
    if (first[i] >= 0)
      t.log(w.tick, t.adults[first[i]], Entry::Consumed, Food, count - missing);
  }
}
} // namespace battle::rts
