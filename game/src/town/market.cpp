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
Inventory Community::prices(int player, TownView &t, Kind next) {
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
        arriving[a.good] += std::max(0, (a.stage == Delivery::Returning ? a.progress : a.quota) - int(a.share));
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
            arriving[Food] += cropInfo(g).meals - int(a.share);
      if (textileJob(r.job) && r.job != Job::Tailor)
        arriving[a.good] += a.good == Wool ? 4 : a.good == Cloth ? 2 : 3;
    }
    if (r.visit.action == Allocation::Sell)
      arriving[r.visit.good] += r.visit.quantity;
    if (m.open)
      for (auto g : goods)
        privateOffer[g] += surplus(t, r, g, w.tick);
  }
  // Signed terms already reserve the goods in the other treasury. Avoid
  // importing the same shortage twice. A failed collection removes the
  // pledge, and spendable stock changes only on delivery at a store.
  if(t.war.stage==WarStage::Collect&&t.war.pledged)
    arriving[t.war.reason]+=t.war.pledged;
  else if(t.war.stage==WarStage::Return&&t.war.carried)
    arriving[t.war.reason]+=t.war.carried;
  // A building already on the map has already paid for its timber and
  // stone. Only the next unfunded project contributes a shortage.
  if (next != Kind::Count) {
    auto cost = t.plans.empty() ? spec(next).cost : t.plans.front().cost();
    target[Wood] = std::max(target[Wood], cost[1] + 18);
    target[Stone] = std::max(target[Stone], cost[2]);
  }
  target[Food] = std::max(target[Food], mouths * 3 + empty * 3);
  for (auto g : crops)
    target[g] = std::max(target[g], 4 + std::max(0, target[Food] - side.stock[0]) / 6);
  const auto duty = t.watchReport(w, player);
  // A minimum complement requires one kit per vacant post. A kit already
  // issued for training is not ordered a second time.
  target[Kit] = std::max({target[Kit], duty.vacancies(),
                          std::min(24, alarm + t.bonus[int(Job::Watch)] + t.bonus[int(Job::Archer)])});
  target[Wood] = std::max(target[Wood], bowTimber * duty.archers.vacancies());
  if(t.watch.archers&&t.armour&&t.plans.empty()&&next!=Kind::Count&&next!=Kind::Farm&&
     w.count(player,Kind::Range,false))
    target[Wood]=std::max(target[Wood],spec(next).cost[1]+duty.bowReserve(t.watch.archers,t.armour));
  if(t.leader.active()){
    // A mandate makes room for production. Keep the player's long-term
    // stock settings intact when the goal expires or the leader changes.
    const int left=t.leader.target-t.leader.progress;
    switch(t.leader.current){
      case TownGoal::Food:target[Food]=std::max(target[Food],mouths*3+left);break;
      case TownGoal::Housing:target[Wood]=std::max(target[Wood],spec(Kind::House).cost[1]+left);break;
      case TownGoal::Defence:target[Kit]=std::max(target[Kit],duty.vacancies()+left);break;
      default:break;
    }
  }
  if(m.office.atHome(TradePolicy::Defence)){
    target[Kit]=std::max(target[Kit],4+duty.vacancies());
    target[Stone]=std::max(target[Stone],6*spec(Kind::Wall).cost[2]);
    target[Wood]=std::max(target[Wood],spec(Kind::Barracks).cost[1]);
  }
  const auto& line=outworks[player];
  // After the farming and trading posts are operating, cut a surplus
  // towards the stockade. Never count a planned bay as delivered timber.
  if(w.householdVictory&&t.adults.size()>=8&&w.config.slots[player].raiders()&&m.open&&w.count(player,Kind::Farm)&&
     !line.entrance&&t.plans.empty()&&!w.count(player,Kind::Palisade,false)&&
     !w.count(player,Kind::Wall,false)&&!w.count(player,Kind::Gate,false)){
    const int bill=spec(Kind::Gate).cost[1]+8*spec(Kind::Palisade).cost[1];
    const int works=next==Kind::Count?0:spec(next).cost[1];
    target[Wood]=std::max(target[Wood],works+bill+18+bowTimber*duty.archers.vacancies());
  }
  // The first covering tower needs more stone than an ordinary town
  // stockpile. Let suppliers prepare for it once a real gate is funded.
  // No goods change hands until a legal site can be paid for.
  if(w.valid(line.entrance)&&!w.valid(line.towers[0])&&!w.valid(line.towers[1])&&
     t.plans.empty()&&side.stock[0]>=mouths){
    const Stock keep=next==Kind::Count?Stock{}:spec(next).cost;
    const auto& tower=spec(Kind::Tower).cost;
    target[Stone]=std::max(target[Stone],tower[2]+keep[2]);
    target[Wood]=std::max(target[Wood],tower[1]+keep[1]+18+bowTimber*duty.archers.vacancies());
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
  return arriving;
}

void Community::offerSurplus(int player, TownView &t) {
  if (!w.config.slots[player].bot())
    return;
  auto &m = t.market;
  const auto &own = m.listings[player];
  if (own.serial && own.serial != automaticOffer[player])
    return;
  const auto &side = w.sides[player];
  const bool enabled = m.automatic && m.open && !m.request.quantity;
  // Roll the market at mealtimes, offset across towns. Keep an advertised
  // lot stable between markets unless the town itself needs the goods.
  int now = w.tick + player * 7 * tickRate;
  const bool opening = now % (day / 4) == 0;
  int mouths = int(t.adults.size());
  for (const auto &f : t.families)
    mouths += int(f.children.size());
  auto keep = [&](Resource g) {
    int floor = std::max(m.goal[g], t.war.demand[warIndex(g)].required);
    if (g == Food)
      floor = std::max(floor, mouths * 4);
    if (g == Wood)
      floor = std::max(floor, 155);
    return floor + m.household[g];
  };
  auto reclaim = [&] {
    Resource good = own.good;
    withdraw(player);
    listings();
    prices(player, t, nextProject(player, t));
    t.war.demand[warIndex(good)].available = t.balance(side, good);
  };
  if (own.serial && (!enabled || m.wanted[own.good] || t.balance(side, own.good) < keep(own.good))) {
    reclaim();
    return;
  }
  if (!enabled || (!opening && automaticOffer[player]))
    return;

  // A town with several markets advertises on the road towards the
  // common trading post. Foreign buyers still have to discover the stall.
  int stall = w.nearest(player, {}, Kind::Market);
  if (!stall)
    return;
  int best = 0;
  int turn = (now / (day / 4) + player) % int(warGoods.size());
  Command order{Verb::Offer, 0, 0, {}, {stall}};
  for (int i = 0; i < int(warGoods.size()); ++i) {
    Resource g = warGoods[i];
    // The buy/sell board includes privately offered goods. Neither those
    // nor promised future deliveries belong to a public export lot.
    int available = m.offered[g];
    for (const auto &r : t.adults)
      available -= surplus(t, r, g, w.tick);
    int units = std::min(available, t.balance(side, g) - keep(g));
    if (own.serial && own.good == g)
      units += own.quantity;
    if (units < 4)
      continue;
    int floor = std::max(m.price[g], m.postSell[g]);
    int ask = std::max(floor, m.postBuy[g] - (units >= 16));
    // Only compete with advertised, discovered prices. A good already
    // sold at cost elsewhere gets less shelf space than an unserved one.
    int competition = 0;
    for (const auto &lot : m.listings) {
      if (&lot == &own || !lot.serial || lot.good != g)
        continue;
      ask = std::max(floor, std::min(ask, lot.price - 1));
      if (lot.price <= floor)
        ++competition;
    }
    int rank = 16 + std::min(units, 18) + 4 * (m.postSell[g] - m.price[g]) +
               (turn == i ? 12 : 0) - 8 * competition;
    if (g == Wood && w.config.slots[player].raiders())
      rank += 15;
    if (rank > best) {
      best = rank;
      order.value = int(g);
      order.target = std::min(units, 8);
      order.rate = ask;
    }
  }
  if (own.serial) {
    // An unchanged price and lot must keep their serial. A buyer could
    // already be en route to the market to collect the order.
    if (best && own.good == Resource(order.value) && own.price == order.rate && own.quantity == order.target)
      return;
    reclaim();
  }
  if (best && marketOrder(player, order).empty()) {
    automaticOffer[player] = own.serial;
    t.war.demand[warIndex(own.good)].available = t.balance(side, own.good);
  }
}

void Community::marketDay(int player, TownView &t) {
  auto &side = w.sides[player];
  const auto &m = t.market;
  if (t.adults.empty() || !w.valid(side.base) || !w.objects[side.base].complete())
    return;
  auto hourNow = hour(w.tick);
  if (hourNow < 6 || hourNow >= 20)
    return;
  const int retain = std::max(std::min(18, m.goal[Wood]), fieldReserve(player, t));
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
  // A runner works both legs of the route. A stall a little farther from
  // the worker can still save a long walk with a full basket.
  std::vector<int> stalls;
  for (int id : w.structures) {
    const auto &b = w.objects[id];
    if (b.owner == player && b.kind == Kind::Market && b.active() && b.complete())
      stalls.push_back(id);
  }
  auto travel = [&](Point from, int via, int home) {
    auto p = w.objects[via].p;
    return distance(from, p) + (home ? 1.2f * distance(p, w.objects[home].p) : 0.f);
  };
  auto closest = [&](const Resident &r, int home) {
    const auto p = w.objects[r.id].p;
    int best = 0;
    float cost = 1e9f;
    for (int id : stalls) {
      float trip = travel(p, id, home);
      if (trip < cost) {cost = trip; best = id;}
    }
    return best;
  };
  auto market = [&](const Resident &r) { return closest(r, t.families[r.family].house); };
  // A family sends at most one shopper at a time. Work, an explicit field
  // order and a visit already underway always take precedence.
  std::vector<int> runner(t.families.size(), -1);
  std::vector<bool> civilian(t.families.size());
  for (int i = 0; i < n; ++i) {
    auto &r = next(i);
    int &choice = runner[r.family];
    if (!military(w.objects[r.id].kind))
      civilian[r.family] = true;
    if (r.visit.automatic)
      choice = -2;
    else if (choice != -2 && available(r)) {
      auto journey = [&](const Resident &person) {
        int stall = m.open ? market(person) : side.base;
        return stall ? travel(w.objects[person.id].p, stall, t.families[person.family].house) : 1e9f;
      };
      if (choice < 0 || journey(r) < journey(next(choice)))
        choice = i;
    }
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
      if (g == Food && need <= home.people && stock.stored >= home.people * 2 && hourNow < 15)
        continue;
      if (g == Wood && (hourNow >= 14 || home.meals.stored < std::min(home.meals.goal, 3 * home.people)))
        continue;
      int pack = std::min(need, 12);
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
      // Protect food money before buying fuel. Food can draw on savings
      // when there is less than half a day at home or night is near.
      int reserve = food && (stock.stored < 2 * home.people || (hourNow >= 15 && stock.stored < 3 * home.people))
                      ? 0 : f.policy.savings;
      if (!food)
        reserve = std::max(reserve, home.people * t.foodPrice);
      int budget = std::max(0, f.coins - reserve);
      int price = m.price[g];
      int paid = std::min(pack, budget / price);
      if (m.open && f.house && paid && ((g!=Food||!side.stock[0])||hourNow<14)) {
        for (int j = 0; j < n; ++j) {
          auto &seller = next(j);
          if (seller.family == i)
            continue;
          int units = std::min(paid, offer(seller, g));
          if (!units)
            continue;
          int stall = closest(seller, f.house);
          if (!stall)
            continue;
          if (food && side.stock[0] >= paid && runner[i] >= 0 &&
              (units < paid || distance(w.objects[seller.id].p, w.objects[stall].p) > 12))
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
      if (stock.incoming || runner[i] == -2)
        continue;
      if (!food && !m.open)
        continue;
      if (!m.open && !urgent && stock.stored >= 2 * home.people)
        continue;
      int carrier = runner[i];
      const bool assisted = carrier < 0;
      if (assisted) {
        // A household on watch can hire a neighbour. When everyone is
        // working, hire only for an urgent meal and choose a household
        // that can spare a runner. The coin is earned at the buyer's door.
        if (!food || (civilian[i] && !urgent) || !f.house || !m.open || !side.stock[0] ||
            stock.stored >= 2 * home.people || budget < price + 1)
          continue;
        float best = 1e9f;
        for (int j = 0; j < n; ++j) {
          const auto &r = next(j);
          int family = r.family;
          if (runner[family] != j || !available(r) || r.id == m.office.resident ||
              t.families[family].policy.trade != Shopping::Open ||
              lookup[family].meals.stored < lookup[family].people)
            continue;
          if (civilian[i] && lookup[family].meals.stored < 2 * lookup[family].people) continue;
          int stall = closest(r, f.house);
          if (!stall) continue;
          float trip = travel(w.objects[r.id].p, stall, f.house);
          if (trip < best) {best = trip; carrier = j;}
        }
        if (carrier < 0)
          continue;
        paid = std::min(pack, (budget - 1) / price);
      }
      auto &shopper = next(carrier);
      int shop = m.open ? closest(shopper, f.house) : side.base;
      // Households collecting their own rations can take the shorter
      // route via the hall. A paid courier must honour the agreed stall.
      if (!assisted && shop && m.open && food && f.house && (stock.stored < home.people * 2 || hourNow >= 16)) {
        const Point startPoint = w.objects[shopper.id].p, goal = w.objects[f.house].p;
        auto trip = [&](int through) {
          auto p = w.objects[through].p;
          return distance(startPoint, p) + distance(goal, p);
        };
        if (trip(side.base) + 3 < trip(shop))
          shop = side.base;
      }
      if (!shop)
        continue;
      bool needsHelp = urgent || t.charter == Charter::Commons || stock.stored < 2 * home.people ||
                       hourNow >= 16;
      bool relief = !assisted && food && (!m.open || (t.charter != Charter::Wages && needsHelp &&
                                                      paid < std::min(pack, home.people)));
      if (relief) {
        price = 0;
        paid = std::min(pack, std::max(0, 4 * home.people - stock.stored));
      }
      // Keep fuel for cooking and building. Relief is taken from the same
      // finite town food as a purchase, and must be carried back as well.
      int availableStock = t.balance(side, g) - (food ? 0 : retain);
      int units = std::min(paid, availableStock);
      if (units <= 0)
        continue;
      Visit v{Allocation::Restock, 0, shop};
      v.automatic = true;
      v.good = g;
      v.quantity = units;
      v.buyer = assisted ? f.id : 0;
      v.payment = units * price + int(assisted);
      f.coins -= v.payment;
      t.balance(side, g) -= units;
      runner[i] = -2;
      runner[shopper.family] = -2;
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
bool Community::commission(Resident &r, Object &u, HarvestClaims &claims) {
  auto &t = towns[u.owner];
  if (!t.market.open || t.families.size() < 2 || t.families[r.family].hunger || hour(w.tick)>=15 ||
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
      if (g == Food && (w.sides[u.owner].stock[0]>=supply[i].people||supply[i].meals.stored >= supply[i].people * 2))
        continue;
      auto job = gathering(g);
      int from = wildSource(u.owner, u.p, job, client.memory > 25 ? 14 : 28, &claims);
      if (from && accept(r, u, job, from, true, client.id, &claims)) {
        claims.record(r, u);
        return true;
      }
    }
  }
  return false;
}
} // namespace battle::rts
