#include "community.hpp"

namespace battle::rts {
namespace {
using enum Resource;
int keep(const Family &f, Resource good) {
  if (good == Food)
    return f.hunger ? 6 : 3;
  if (good == Wood)
    return 1;
  if (good == Kit)
    return 1;
  return 0;
}
int surplus(const TownView &t, const Resident &r, Resource good, int tick) {
  if (tick < r.tradeAfter || t.families[r.family].policy.trade != Shopping::Open)
    return 0;
  if (r.visit.active() && r.visit.good == good)
    return 0;
  return std::max(0, r.possessions[good] - keep(t.families[r.family], good));
}
} // namespace
void Community::prices(int player, TownView &t, Kind next) {
  const auto &side = w.sides[player];
  auto &m = t.market;
  m.open = w.count(player, Kind::Market) > 0;
  Inventory target = m.goal, privateOffer, arriving;
  int mouths = int(t.adults.size()), alarm = 0, empty = 0;
  m.household = {};
  auto households = t.provisions(w);
  for (size_t i = 0; i < t.families.size(); ++i) {
    if (t.families[i].policy.trade == Shopping::Closed)
      continue;
    m.household[Food] += households[i].meals.shortage();
    m.household[Wood] += households[i].fuel.shortage();
  }
  for (auto &f : t.families) {
    mouths += int(f.children.size());
    if (f.memory > 25)
      ++alarm;
    if (!f.pantry)
      ++empty;
  }
  for (auto &r : t.adults) {
    auto &a = r.agreement;
    if (a.publicWork()) {
      if (harvest(r.job) || a.stage == Delivery::Import)
        arriving[a.good] += a.stage == Delivery::Returning ? a.progress : a.quota;
      if (r.job == Job::Trade && a.stage == Delivery::Returning) {
        auto &u = w.objects[r.id];
        if (u.cargo != Gold)
          arriving[u.cargo] += u.load;
      }
      if (r.job == Job::Smith)
        ++arriving[Kit];
      if (r.job == Job::Cook)
        for (auto g : crops)
          if (a.craft.inputs[g])
            arriving[Food] += cropInfo(g).meals;
      if (textileJob(r.job) && r.job != Job::Tailor)
        arriving[a.good] += a.good == Wool ? 4 : a.good == Cloth ? 2 : 3;
    }
    if (r.visit.action == Allocation::Sell)
      arriving[r.visit.good] += r.visit.quantity;
    if (m.open)
      for (auto g : goods)
        privateOffer[g] += surplus(t, r, g, w.tick);
  }
  // A building already on the map has already paid for its timber and
  // stone. Only the next unfunded project contributes a shortage.
  if (next != Kind::Count) {
    auto &cost = spec(next).cost;
    target[Wood] = std::max(target[Wood], cost[1] + 18);
    int stone = t.plans.empty() ? cost[2] : t.plans.front().stone();
    target[Stone] = std::max(target[Stone], stone);
  }
  target[Food] = std::max(target[Food], mouths * 3 + empty * 3);
  for (auto g : crops)
    target[g] = std::max(target[g], 4 + std::max(0, target[Food] - side.stock[0]) / 6);
  const auto duty = t.watchReport(w, player);
  // A minimum complement requires one kit per vacant post. A kit already
  // issued for training is not ordered a second time.
  target[Kit] = std::max({target[Kit], duty.vacancies(),
                          std::min(24, alarm + t.bonus[int(Job::Watch)] + t.bonus[int(Job::Archer)])});
  target[Wood] = std::max(target[Wood], 6 * duty.archers.vacancies());
  if(m.office.atHome(TradePolicy::Defence)){
    target[Kit]=std::max(target[Kit],4+duty.vacancies());
    target[Stone]=std::max(target[Stone],6*spec(Kind::Wall).cost[2]);
    target[Wood]=std::max(target[Wood],spec(Kind::Barracks).cost[1]);
  }
  int kits = std::max(0, target[Kit] - t.armour - arriving[Kit]);
  target[Ore] = std::max(target[Ore], kits * 4);
  target[Wood] += kits * 2;
  for (auto g : goods)
    target[g] = std::max(target[g], t.textiles.materials[g]);
  if (!t.market.request.buy && t.market.request.quantity) {
    auto offer = t.market.request;
    target[offer.good] = std::max(target[offer.good], offer.quantity);
  }
  constexpr Inventory base{{1, 1, 2, 0, 3, 10, 1, 2, 2, 3, 1, 1, 1, 1}};
  for (auto g : goods) {
    int stock = t.balance(side, g);
    int available = stock + arriving[g];
    m.wanted[g] = std::max(0, target[g] - available);
    m.offered[g] = privateOffer[g] + std::max(0, stock - target[g]);
    int supply = available + privateOffer[g];
    int price = base[g], buyers = target[g] + m.household[g];
    if (supply * 2 < buyers)
      price += 2;
    else if (supply < buyers)
      ++price;
    else if (supply > 2 * buyers)
      price = std::max(1, price - 1);
    m.price[g] = price;
    m.postBuy[g] = post.quote(g, true);
    m.postSell[g] = post.quote(g, false);
  }
  t.foodPrice = m.price[Food];
}
void Community::marketDay(int player, TownView &t) {
  auto &side = w.sides[player];
  const auto &m = t.market;
  if (t.adults.empty() || !w.valid(side.base) || !w.objects[side.base].complete())
    return;
  auto hourNow = hour(w.tick);
  if (hourNow < 6 || hourNow >= 20)
    return;
  auto lookup = t.provisions(w);
  const int n = int(t.adults.size());
  int start = (w.tick / tickRate) % n;
  auto next = [&](int i) -> Resident & { return t.adults[(i + start) % n]; };
  auto available = [&](const Resident &r) {
    const auto &u = w.objects[r.id];
    return !u.controlled() && u.kind == Kind::Worker && r.post.duty!=Duty::Shelter && !u.enemy && !u.load && r.choice == Job::Auto &&
           r.manualUntil <= w.tick && r.freeUntil <= w.tick && !r.fitting && !r.visit.active() &&
           !r.agreement.active();
  };
  auto market = [&](const Resident &r) { return w.nearest(player, w.objects[r.id].p, Kind::Market); };
  // A family sends at most one shopper at a time. Work, an explicit field
  // order and a visit already underway always take precedence.
  std::vector<int> runner(t.families.size(), -1);
  for (int i = 0; i < n; ++i) {
    auto &r = next(i);
    int &choice = runner[r.family];
    if (r.visit.automatic)
      choice = -2;
    else if (choice == -1 && available(r))
      choice = i;
  }
  auto offer = [&](Resident &seller, Resource g) {
    if (!available(seller) || t.families[seller.family].policy.trade != Shopping::Open)
      return 0;
    int tradable = surplus(t, seller, g, w.tick);
    if (g == Food || g == Wood) {
      auto &supply = lookup[seller.family].forGood(g);
      tradable = std::min(tradable, std::max(0, supply.personal - supply.need()));
    }
    return tradable;
  };
  auto take = [&](Resident &seller, Resource g, int quantity) {
    seller.possessions[g] -= quantity;
    if (g == Food || g == Wood)
      lookup[seller.family].forGood(g).personal -= quantity;
    runner[seller.family] = -2;
  };
  // Rotate the first family and check meals before firewood.
  const int families = int(t.families.size());
  for (auto g : {Food, Wood})
    for (int k = 0; k < families; ++k) {
      int i = (k + w.tick / tickRate) % families;
      auto &f = t.families[i];
      auto &home = lookup[i];
      auto &stock = home.forGood(g);
      int need = stock.need();
      if (!need || stock.incoming)
        continue;
      if (g == Food && need < home.people && stock.stored >= home.people * 2 && hourNow < 16)
        continue;
      int pack = std::min(need, 8);
      if (f.house && stock.personal && runner[i] != -2) {
        auto *chest = t.chest(f.house);
        int space = chestLimit(w.objects[f.house].kind) - chest->used() - t.reservedSpace(f.house);
        for (int j = 0; j < n && space > 0; ++j) {
          auto &owner = next(j);
          if (owner.family != i || !available(owner) || w.tick < owner.tradeAfter || !owner.possessions[g])
            continue;
          Visit v{Allocation::Deposit, f.house, f.house};
          v.automatic = true;
          v.good = g;
          v.quantity = std::min({pack, space, owner.possessions[g]});
          take(owner, g, v.quantity);
          beginVisit(owner, w.objects[owner.id], v);
          stock.incoming += v.quantity;
          break;
        }
        if (stock.incoming)
          continue;
      }
      if (f.policy.trade == Shopping::Closed || f.held)
        continue;
      bool food = g == Food;
      bool urgent = food && stock.stored < home.people;
      // Keep one meal per person before buying nonessential goods. Emergency
      // purchases can use the savings floor for food only.
      int reserve = urgent ? 0 : f.policy.savings;
      if (!food)
        reserve = std::max(reserve, home.people * t.foodPrice);
      int budget = std::max(0, f.coins - reserve);
      int price = m.price[g];
      int paid = std::min(pack, budget / price);
      if (m.open && f.house && paid) {
        for (int j = 0; j < n; ++j) {
          auto &seller = next(j);
          if (seller.family == i)
            continue;
          int units = std::min(paid, offer(seller, g));
          if (!units)
            continue;
          int stall = market(seller);
          if (!stall)
            continue;
          Visit v{Allocation::Neighbour, 0, stall};
          v.automatic = true;
          v.buyer = f.id;
          v.good = g;
          v.quantity = units;
          v.payment = units * price;
          f.coins -= v.payment;
          take(seller, g, units);
          beginVisit(seller, w.objects[seller.id], v);
          stock.incoming += units;
          break;
        }
      }
      if (stock.incoming || runner[i] < 0)
        continue;
      if (!food && !m.open)
        continue;
      if (!m.open && !urgent && stock.stored >= 2 * home.people)
        continue;
      auto &shopper = next(runner[i]);
      int shop = m.open ? market(shopper) : side.base;
      if (!shop)
        continue;
      bool relief =
          food && (!m.open || (t.charter != Charter::Wages && paid < std::min(pack, home.people) &&
                               (urgent || t.charter == Charter::Commons || stock.stored < 2 * home.people ||
                                hourNow >= 16)));
      if (relief) {
        price = 0;
        paid = std::min(pack, std::max(0, 3 * home.people - stock.stored));
      }
      // Keep fuel for cooking and building. Relief is taken from the same
      // finite town food as a purchase, and must be carried back as well.
      int availableStock = t.balance(side, g) - (food ? 0 : std::min(18, m.goal[Wood]));
      int units = std::min(paid, availableStock);
      if (units <= 0)
        continue;
      Visit v{Allocation::Restock, 0, shop};
      v.automatic = true;
      v.good = g;
      v.quantity = units;
      v.payment = units * price;
      f.coins -= v.payment;
      t.balance(side, g) -= units;
      runner[i] = -2;
      beginVisit(shopper, w.objects[shopper.id], v);
      stock.incoming += units;
    }
  if (!m.open)
    return;
  Inventory outstanding = m.wanted;
  int staffing = t.watchReport(w, player).vacancies()+(m.office.atHome(TradePolicy::Defence)?4:0);
  for (int i = 0; i < n; ++i) {
    auto &r = next(i);
    if (!available(r) || runner[r.family] == -2)
      continue;
    auto &f = t.families[r.family];
    if (f.policy.trade == Shopping::Closed)
      continue;
    if (f.memory > 25 && !r.personalKit && !r.possessions[Kit] &&
        t.armour > std::max({1, staffing, t.bonus[int(Job::Watch)] + t.bonus[int(Job::Archer)]}) &&
        f.coins - m.price[Kit] >= f.policy.savings) {
      auto *box = t.chest(f.house);
      if (!box || !box->stock[Kit]) {
        Visit v{Allocation::Buy, 0, market(r)};
        if (!v.destination)
          continue;
        v.good = Kit;
        v.quantity = 1;
        v.payment = m.price[Kit];
        v.automatic = true;
        f.coins -= v.payment;
        --t.armour;
        runner[r.family] = -2;
        beginVisit(r, w.objects[r.id], v);
        continue;
      }
    }
    for (auto g : goods) {
      int money = std::max(0, side.stock[3] - m.goal[Gold]);
      int price = m.price[g];
      int units = std::min({outstanding[g], offer(r, g), money / price, 6});
      if (units <= 0)
        continue;
      Visit v{Allocation::Sell, 0, market(r)};
      if (!v.destination)
        continue;
      v.good = g;
      v.quantity = units;
      v.payment = units * price;
      v.automatic = true;
      outstanding[g] -= units;
      side.stock[3] -= v.payment;
      take(r, g, units);
      beginVisit(r, w.objects[r.id], v);
      break;
    }
  }
}
bool Community::commission(Resident &r, Object &u) {
  auto &t = towns[u.owner];
  if (!t.market.open || t.families.size() < 2 || t.families[r.family].hunger ||
      t.families[r.family].policy.trade != Shopping::Open)
    return false;
  auto supply = t.provisions(w);
  for (auto g : {Food, Wood}) {
    if (!t.market.household[g])
      continue;
    for (int i = 0; i < int(t.families.size()); ++i) {
      auto &client = t.families[i];
      if (r.family == i || !client.house || client.held || client.policy.trade == Shopping::Closed ||
          client.coins < t.market.price[g] + (g == Wood ? client.policy.savings : 0))
        continue;
      if (!supply[i].forGood(g).shortage() || supply[i].forGood(g).incoming)
        continue;
      if (g == Food && supply[i].meals.stored >= supply[i].people * 2)
        continue;
      auto job = gathering(g);
      int from = wildSource(u.owner, u.p, job, client.memory > 25 ? 14 : 28);
      if (from && accept(r, u, job, from, true, client.id))
        return true;
    }
  }
  return false;
}
} // namespace battle::rts
