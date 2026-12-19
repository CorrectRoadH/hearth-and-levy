#include "town_fixture.hpp"
using namespace town_test;

namespace {
using enum Resource;

struct Village : Game {
  TownView &town = const_cast<TownView &>(t);
  int stall = spawn(Market, {0, -9});

  Village() {
    spawn(Farm, {-2, 11});
    step(tickRate);
    for (const auto &f : t.families) {
      Command close{Verb::Household, int(HouseRule::Trade), int(Shopping::Closed), {}, {f.house}};
      close.serial = f.id;
      send(close);
    }
  }
  const WarDemand &demand(Resource g) const { return t.war.demand[warIndex(g)]; }
  void exhaust(Kind kind) {
    for (int key : w.sources) {
      auto &source = w.objects[key];
      if (source.kind == kind && distance(source.p, side.capital) < 32)
        source.amount = source.hp = 0;
    }
    w.rebuild();
  }
  // Keep all workers out of the economy while mealtimes, market quotes
  // and household decisions advance on the real host clock.
  void observe(int seconds) {
    while (seconds > 0) {
      for (int seat = 0; seat < 2; ++seat) {
        Command hold{Verb::Hold};
        for (const auto &r : host.view(seat).adults)
          hold.ids.push_back(r.id);
        check(host.request(seat, hold).empty(), "hold workers");
      }
      step(std::min(20, seconds) * tickRate);
      seconds -= 20;
    }
  }
  void famine() {
    exhaust(Berries);
    side.stock[0] = 0;
    for (auto &f : town.families)
      f.pantry = 0;
  }
};

void votes() {
  Village g;
  for (Resource good : warGoods)
    g.send({Verb::Reserve, int(good), 500});
  g.send({Verb::Reserve, int(Sword), 32});
  g.observe(65);
  for (Resource good : warGoods)
    check(g.t.market.wanted[good] && !g.demand(good).pressure, "a reserve slider created a grievance");

  g.famine();
  auto *box = g.town.chest(g.t.families[0].house);
  box->stock[Food] = 15;
  g.observe(30);
  const auto &food = g.demand(Food);
  check(food.required == 4 && food.support == 1 && !food.majority(2),
        "a full private pantry cast two votes");
  check(g.t.families[0].grievance[warIndex(Food)] < warSupport &&
            g.t.families[1].grievance[warIndex(Food)] >= warSupport,
        "wrong household petitioned");
  box->stock[Food] = 0;
  g.observe(35);
  check(food.majority(2) && g.t.war.declarations == 0, "starving unarmed households");
  g.side.stock[0] = 8;
  g.observe(1);
  check(!food.shortage() && !food.majority(2), "replenishment did not end the petition");
  g.observe(25);
  check(!food.pressure, "grievance never subsided");
}

void bottlenecks() {
  Village g;
  g.exhaust(Rock);
  g.side.stock[2] = 0;
  g.send({Verb::Plan, int(Tower), 0, g.side.capital + Point{10, -11}});
  g.observe(60);
  const auto &stone = g.demand(Stone);
  check(stone.required == spec(Tower).cost[2] && stone.majority(2), "stalled stone project");
  g.send({Verb::CancelPlan});
  g.observe(1);
  check(!stone.shortage(), "cancelled project continued to press for stone");
  g.spawn(Forge, {-14, -2});
  g.exhaust(Kind::Ore);
  g.send({Verb::WatchPlan, int(WatchRule::Guards), 1});
  g.observe(60);
  const auto &ore = g.demand(Resource::Ore);
  check(ore.required == 4 && ore.majority(2), "smith could not fill a watch vacancy");
  ++g.town.armoury[Resource::Sword];
  g.observe(1);
  check(!ore.shortage(), "a finished kit did not satisfy the ore need");

  Village winter;
  winter.side.stock[1] = 0;
  winter.observe(110);
  check(!winter.demand(Wood).pressure, "households ignored local timber");
  winter.observe(35);
  check(winter.t.families[0].cold && winter.demand(Wood).majority(2), "cold hearths went unnoticed");
}

void relief(bool foreign) {
  Village g;
  g.famine();
  g.observe(14);
  const auto &food = g.demand(Food);
  check(food.shortage() == 8 && !food.majority(2), "shortfall became instant war");
  if (foreign) {
    int market = g.w.spawn(Market, 1, g.side.capital + Point{15, -3});
    Command offer{Verb::Offer, int(Food), 8, {}, {market}, false, 1};
    check(g.host.request(1, offer).empty(), "seller listing");
  }
  // The ordinary commercial cushion would prevent this purchase.
  // Emergency trade still respects the protected 81 coins and cart wage.
  g.send({Verb::Reserve, int(Gold), 81});
  g.send({Verb::TradeOffice, int(TradeOrder::Appoint), g.id});
  g.send({Verb::TradePolicy, 1});
  g.stop();
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  check(g.r().agreement.good == Food && g.r().agreement.partner == (foreign ? 1 : -1) &&
            g.r().agreement.quota == 8 && g.side.stock[3] >= 81,
        "wrong emergency contract");
  g.send({Verb::TradePolicy, 0});
  g.step(tickRate);
  check(food.arriving == 8 && !food.shortage() && !g.side.stock[0], "cart was ignored or credited early");
  g.until([&] { return g.side.trips == 1; }, 42);
  check(g.t.market.office.spent == (foreign ? 8 : 16) && g.side.stock[0] == 8 &&
            g.w.sides[1].earned == (foreign ? 8 : 0),
        "emergency settlement");
}

void kitchenImport(bool recall) {
  Village g;
  g.famine();
  g.observe(30); // A household has missed an actual meal.
  auto &post = const_cast<Exchange &>(g.host.exchange());
  post.stock[Food] = post.stock[Peas] = post.stock[Barley] = 0;
  g.side.stock[1] = g.side.stock[2] = 0;
  g.town.granary = {};
  g.town.textiles.stock = {};
  const int wheat = post.stock[Wheat], cost = 7 * post.quote(Wheat, true);
  const int cook = g.t.adults[1].id;
  // A cheaper one-unit listing cannot fuel a batch and keep a seed.
  int seller = g.w.spawn(Market, 1, g.side.capital + Point{15, -3});
  check(g.host.request(1, {Verb::Offer, int(Wheat), 1, {}, {seller}, false, 1}).empty() &&
            g.t.market.listings[1].serial, "small grain listing");
  g.send({Verb::TradeOffice, int(TradeOrder::Appoint), g.id});
  g.send({Verb::TradeOffice, int(TradeOrder::Foreign), int(TradePolicy::Tax)});
  g.send({Verb::Assign, int(Job::Cook), 0, {}, {cook}});
  g.send({Verb::Assign, int(Job::Smith), 0, {}, {g.t.adults[2].id, g.t.adults[3].id}});
  g.set(Job::Trade);
  g.send({Verb::Reserve, int(Gold), 100 - 3 - cost + 1});
  g.send({Verb::TradePolicy, 1});
  g.step(2 * tickRate);
  check(!g.r().agreement.active() && g.side.stock[3] == 100 && post.stock[Wheat] == wheat,
        "bought less than one usable recipe or spent the protected reserve");
  g.send({Verb::Reserve, int(Gold), 100 - 3 - cost});
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  check(g.u.cargo == Gold && g.u.load == cost && g.r().agreement.good == Wheat &&
            g.r().agreement.quota == 7 && post.stock[Wheat] == wheat - 7,
        "emergency ingredient cart was not paid from real stocks");
  g.send({Verb::TradePolicy, 0});
  g.step(tickRate);
  check(!g.t.granary[Wheat] && !g.side.stock[0] && !g.demand(Food).arriving,
        "reserved grain counted as prepared food");
  if (recall) {
    g.stop();
    g.stop();
    g.until([&] { return !g.u.load; });
    check(post.stock[Wheat] == wheat && g.side.stock[3] == 100 && !g.side.trips &&
              !g.t.heldCoins && !g.t.granary[Wheat],
          "recalled ingredient cart lost money or duplicated grain");
    return;
  }
  g.until([&] { return g.side.trips == 1; }, 42);
  check(g.t.market.office.spent == cost && !g.side.stock[0] && !g.t.mealsCooked,
        "foreign cargo bypassed the cook");
  // A laden return can arrive after kitchens close. The first
  // morning shift must still turn exactly one recipe into food.
  g.until([&] { return g.t.mealsCooked > 0; }, Community::day / tickRate);
  check(g.t.mealsCooked == cropInfo(Wheat).meals && g.t.granary[Wheat] == 1 &&
            post.stock[Wheat] == wheat - 7 && !g.side.stock[1],
        "imported wheat did not become a real batch with a seed left over");
}

void noSupplier() {
  Village g;
  g.famine();
  g.observe(15);
  auto &post = const_cast<Exchange &>(g.host.exchange());
  post.stock[Food] = 0;
  int seller = g.w.spawn(Market, 1, {18, -6});
  check(g.host.request(1, {Verb::Offer, int(Food), 8, {}, {seller}, false, 1}).empty(), "hidden offer");
  g.set(Job::Trade);
  g.send({Verb::TradeOffice, int(TradeOrder::Appoint), g.id});
  g.send({Verb::TradePolicy, 1});
  g.step(5 * tickRate);
  check(!g.t.market.listings[1].serial && !g.r().agreement.active() && !g.demand(Food).arriving,
        "hidden listing or depleted post funded relief");
  g.send({Verb::Reserve, int(Gold), 100});
  g.w.sight[0].reveal(g.w.objects[seller].p, 4);
  g.step(5 * tickRate);
  check(g.t.market.listings[1].serial && !g.r().agreement.active() && g.side.stock[3] == 100,
        "trader spent protected gold");
  g.send({Verb::TradePolicy, 0});
  g.send({Verb::Reserve, int(Gold), 0});
  g.step(3 * tickRate);
  check(!g.r().agreement.active() && !g.u.load, "emergency overrode manual trade");
}

void fundedCart() {
  Village g;
  g.keepBystanders = true;
  g.famine();
  g.observe(15);
  g.send({Verb::Reserve, int(Gold), 98});
  g.send({Verb::TradeOffice, int(TradeOrder::Appoint), g.id});
  g.send({Verb::TradePolicy, 1});
  g.set(Job::Trade);
  const int before = g.t.nextTicket;
  g.step(3 * tickRate);
  check(g.t.nextTicket == before && g.side.stock[3] == 100 && !g.t.heldCoins,
        "a trader was hired with the reserve needed to buy one meal");
  // Three coins for the shift and two for the meal, with no spare change.
  g.send({Verb::Reserve, int(Gold), 95});
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  check(g.side.stock[3] == 95 && g.t.heldCoins == 3 && g.u.load == 2 && g.r().agreement.quota == 1,
        "a fundable relief trip was charged a second wage");
  g.send({Verb::TradePolicy, 0});
  Command hold{Verb::Hold};
  for (const auto &r : g.t.adults)
    if (r.id != g.id)
      hold.ids.push_back(r.id);
  g.send(hold);
  g.until([&] { return g.side.trips == 1; }, 42);
  check(g.side.stock[3] == 95 && !g.t.heldCoins && g.r().earned == 3 && g.side.stock[0] == 1,
        "relief purchase and trader failed to settle exactly once");

  Village shared;
  shared.side.stock[0] = 9;
  shared.side.stock[3] = 2;
  shared.purse = coins(shared.w, shared.host);
  shared.send({Verb::Buy, int(Food), 1, {}, {shared.stall}});
  shared.set(Job::Trade);
  shared.until([&] { return shared.r().agreement.stage == Delivery::Import; });
  check(!shared.side.stock[3] && !shared.t.heldCoins && shared.t.heldMeals == 1 && shared.u.load == 2,
        "an eligible service meal was priced as a cash wage");
}

void partialSupplies() {
  Village g;
  g.side.stock[2] = 0;
  g.send({Verb::Plan, int(Tower), 0, g.side.capital + Point{10, -11}});
  const auto &stone = g.demand(Stone);
  g.observe(90);
  check(!stone.pressure, "ignored a local quarry");
  g.observe(95);
  check(stone.majority(2), "unworked quarry prevented a petition forever");
  g.send({Verb::Buy, int(Stone), 1, {}, {g.stall}});
  g.set(Job::Trade);
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  int before = stone.pressure;
  g.step(tickRate);
  check(stone.arriving == 1 && stone.shortage() == spec(Tower).cost[2] - 1 && stone.pressure > before &&
            stone.majority(2),
        "one small delivery concealed a lasting shortage");
}

int openMarket(Village &g) {
  g.w.config.slots[1].seat = Seat::Normal;
  int stall = g.w.spawn(Market, 1, {22, -7});
  g.w.spawn(Farm, 1, {30, 12});
  check(g.host.request(1, {Verb::TradePolicy, 1}).empty(), "seller automation");
  return stall;
}

void offer(bool competing) {
  Village g;
  int stall = openMarket(g);
  auto &seller = const_cast<TownView &>(g.host.view(1));
  auto &owner = seller.adults.front();
  owner.possessions[Food] = 40;
  auto &stock = g.w.sides[1].stock;
  stock[0] = 48;
  stock[2] = 40;
  g.send({Verb::Offer, int(Food), 8, {}, {g.stall}, false, 2});
  g.step(tickRate);
  const auto &lot = seller.market.listings[1];
  check(!lot.serial && seller.market.offered[Food] > 0, "private stock went on public sale");
  if (competing)
    g.w.sight[1].reveal(g.w.objects[g.stall].p, 4);
  int keep = seller.market.goal[Food] + seller.market.household[Food];
  stock[0] = keep + 8;
  g.step(tickRate);
  check(lot.serial && lot.market == stall && lot.quantity == 8 && lot.good == Food &&
            lot.price == (competing ? 1 : 2) && stock[0] == keep,
        "local or competing price");
  auto saved = lot;
  g.step(tickRate * 3);
  check(lot == saved && stock[0] == keep && owner.possessions[Food] == 40 && !g.t.market.listings[1].serial,
        "duplicate or undiscovered lot");
  check(g.host.request(1, {Verb::TradePolicy, 0}).empty(), "close bot trade");
  g.step(tickRate);
  check(!lot.serial && stock[0] == keep + 8 && g.t.market.listings[0].price == 2,
        "automatic withdrawal touched a player's lot or lost seller stock");
}

void paidPassage() {
  Village g;
  g.keepBystanders=true;
  g.w.config.slots[0].seat = Seat::Normal;
  int stall = openMarket(g);
  g.w.sight[0].reveal(g.w.objects[stall].p, 4);
  g.side.stock[0] = 16;
  g.step(tickRate);
  check(g.t.market.listings[1].good == Food && g.t.market.listings[1].price == 1, "discovered rival");
  g.send({Verb::TradePolicy, 1});
  g.set(Job::Trade);
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  const auto &seller = g.w.sides[1];
  check(g.u.tradePartner == 1 && g.r().agreement.partner == 1 && !g.t.market.listings[1].serial &&
            !seller.earned,
        "unfunded or duplicated public contract");
  g.send({Verb::TradePolicy, 0});
  bool inRange = false;
  for (int k = 0; k < Community::day && !g.side.trips; ++k) {
    g.step();
    inRange |= distance(g.u.p, seller.capital) < g.w.range(g.w.objects[seller.base]);
    check(g.u.hp == g.u.maxHp, "seller attacked its contracted trader");
  }
  check(inRange && seller.earned == 8 && g.t.market.office.spent == 8 && g.side.trips == 1 &&
            g.u.tradePartner == -1,
        "foreign delivery or end of safe conduct");
}

void emergencyKitchen() {
  Village g;
  g.famine();
  g.side.stock[1] = 0;
  g.town.granary[Wheat] = 7;
  g.set(Job::Cook);
  g.until([&] { return g.r().job == Job::Cook && g.r().agreement.active(); });
  auto inputs = g.r().agreement.craft.inputs;
  check(inputs[Wheat] == 6 && !inputs[Wood] && g.t.granary[Wheat] == 1, "emergency fuel reservation");
  g.stop();
  check(g.t.granary[Wheat] == 7 && !g.t.mealsCooked, "cancelled emergency meal was consumed");
  g.set(Job::Cook);
  // A laden return can arrive after kitchens close. The first
  // morning shift must still turn exactly one recipe into food.
  g.until([&] { return g.t.mealsCooked > 0; }, Community::day / tickRate);
  check(g.t.mealsCooked == cropInfo(Wheat).meals && g.t.granary[Wheat] == 1 && !g.side.stock[1],
        "emergency yield or seed reserve");
  g.step(3 * tickRate);
  check(!g.r().agreement.active() && g.t.granary[Wheat] == 1, "last grain used as fuel");
}

enum class Harvest { Normal, Inherited, LastUnit, Destroyed };
void sowingShare(Harvest outcome) {
  Village g;
  g.famine();
  g.side.stock[3] = 0;
  g.purse = coins(g.w, g.host);
  g.town.granary = {};
  g.town.granary[Peas] = 1;
  int field = g.w.nearest(0, g.side.capital, Farm);
  auto &plot = g.w.objects[field];
  const int family = g.family().id;
  g.set(Job::Sow);
  g.until([&] { return g.r().agreement.share; });
  g.stop();
  check(g.t.granary[Peas] == 1 && !plot.field.shareResident && !plot.field.sower,
        "cancelled planter kept a crop claim or lost the seed");
  Command plant{Verb::Target, 0, field, {}, {g.id}};
  g.send({Verb::Charter, int(Charter::Wages)});
  check(!g.host.request(0, plant).empty() && g.t.granary[Peas] == 1, "planting bypassed wage-only charter");
  g.send({Verb::Charter, int(Charter::Reciprocal)});
  g.send(plant);
  g.until([&] { return !plot.field.empty(); });
  check(!g.t.granary[Peas] && plot.field.shareResident == g.id && plot.field.shareFamily == family,
        "a zero-funds town could not sow its last seed on a deferred share");
  if (outcome == Harvest::Destroyed) {
    plot.hp = 0;
    g.observe(cropInfo(Peas).seconds + 1);
    check(!plot.amount && !g.r().possessions[Peas] && !g.t.granary[Peas], "destroyed field paid out");
    return;
  }
  g.observe(cropInfo(Peas).seconds + 1);
  const int yield = cropInfo(Peas).yield;
  check(plot.amount == yield && !g.r().possessions[Peas], "paid a planter before any crop was cut");
  int harvester = 0, heir = 0;
  for (const auto &r : g.t.adults)
    if (r.family != g.r().family)
      harvester = r.id;
    else if (r.id != g.id)
      heir = r.id;
  const bool lostSower = outcome == Harvest::Inherited;
  if (lostSower) {
    g.u.hp = 0;
    g.step();
  }
  if (outcome == Harvest::LastUnit)
    plot.amount = 1;
  g.send({Verb::Assign, int(Job::Food), 0, {}, {harvester}});
  g.until([&] { return g.w.objects[harvester].load > 0; });
  if (outcome == Harvest::LastUnit) {
    check(!plot.amount && plot.field.empty() && !plot.field.shareResident && !g.r().possessions[Peas],
          "last cut paid out twice or left an outstanding crop claim");
    return;
  }
  auto paid = [&] {
    return lostSower ? g.t.household(family)->inheritance[Peas] + g.t.find(heir)->possessions[Peas]
                     : g.r().possessions[Peas];
  };
  check(plot.amount == yield - 2 && !plot.field.shareResident && !plot.field.shareFamily &&
            g.w.objects[harvester].load == 1 && paid() == 1,
        "sower's share did not come from first cut");
  g.until([&] { return plot.amount < yield - 2; });
  check(plot.amount == yield - 3 && paid() == 1, "sower or heir paid twice");
}

void growingVillage(World &w) {
  village(w);
  auto at = w.sides[0].capital;
  w.spawn(Market, 0, at + Point{0, -9});
  w.spawn(Farm, 0, at + Point{-2, 11});
  for (int i = 0; i < 24; ++i)
    w.spawn(Worker, 0, at + Point{-13.f + float(i % 4), -5.f + float(i / 4)});
}

void farmPriority(int meals, int wood, Kind expected, bool explicitPlan = false) {
  World world(config(), growingVillage);
  world.sides[0].stock = {meals, wood, 90, 100};
  Community host(world);
  Command manual{Verb::Hold};
  for (const auto &r : host.view(0).adults)
    manual.ids.push_back(r.id);
  check(host.request(0, manual).empty(), "hold builders");
  if (explicitPlan)
    check(host.request(0, {Verb::Plan, int(Tower), 0, world.sides[0].capital + Point{10, -11}}).empty(),
          "queued tower");
  for (int tick = 0; tick < 5 * tickRate; ++tick)
    host.step();
  check(world.count(0, Farm, false) == 1 + int(expected == Farm) &&
            world.count(0, House, false) == 2 + int(expected == House) &&
            world.count(0, Tower, false) == int(expected == Tower),
        "farm priority ignored supplies or human plan");
}

void farmTimber(bool emergency) {
  World world(config(), growingVillage);
  auto &side = world.sides[0];
  const int cost = spec(Farm).cost[1];
  side.stock = {emergency ? 0 : 12, cost, 90, 100};
  Community host(world);
  auto &t = const_cast<TownView &>(host.view(0));
  const int cook = t.adults.front().id, shopper = t.adults[1].id;
  Command hold{Verb::Hold};
  for (const auto &r : t.adults)
    if (r.id != cook && (emergency || r.id != shopper))
      hold.ids.push_back(r.id);
  check(host.request(0, hold).empty(), "hold field crew");
  check(host.request(0, {Verb::Assign, int(Job::Cook), 0, {}, {cook}}).empty(), "assign field cook");
  t.granary[Wheat] = emergency ? 5 : 7;
  // One shopper can afford firewood and a cook wants a log. Both must
  // leave the farm funded unless the last meal depends on that log.
  auto &family = t.families[t.find(shopper)->family];
  family.pantry = 10;
  const int money = coins(world, host);
  for (int i = 0; i < tickRate; ++i)
    host.step();
  const auto &a = t.find(cook)->agreement;
  check(a.active() && a.craft.inputs[Wood] == int(emergency) &&
            a.craft.inputs[Wheat] == (emergency ? 4 : 6) && t.granary[Wheat] == 1 &&
            side.stock[1] == cost - int(emergency),
        "farm reserve blocked a last meal or leaked to another job");
  for (int i = 0; i < 3 * tickRate; ++i)
    host.step();
  check(world.count(0, Farm, false) == (emergency ? 1 : 2) &&
            side.stock[1] == (emergency ? cost - 1 : 0) && coins(world, host) == money,
        "farm foundation ignored its actual timber bill");
}

void sharedSource() {
  Game g;
  const int first = g.w.nearest(-1, g.side.capital, Tree);
  int second = g.w.spawn(Tree, -1, g.side.capital + Point{13, 0});
  g.w.objects[first].amount = 18;
  const int crew = g.t.adults[1].id, alternate = g.t.adults[2].id, relief = g.t.adults[3].id;
  g.send({Verb::Charter, int(Charter::Wages)});
  g.personal(Job::Timber);
  g.until([&] { return g.u.load == 1; });
  check(g.r().agreement.quota == 7 && g.r().workplace == first, "wrong personal claim");
  g.send({Verb::Assign, int(Job::Timber), 0, {}, {crew, alternate}});
  g.step(tickRate);
  // A cut log has already left the tree. Subtracting the original seven
  // again would leave fewer than eleven for the next person.
  check(g.t.find(crew)->agreement.quota == 11 && g.t.find(crew)->workplace == first &&
            g.t.find(alternate)->workplace == second && g.t.find(alternate)->agreement.quota == 14,
        "cutters ignored a claim, counted carried logs twice or skipped a second tree");
  g.until([&] { return g.w.objects[crew].load == 1; });
  g.send({Verb::Assign, int(Job::Stone), 0, {}, {crew}});
  g.send({Verb::Assign, int(Job::Timber), 0, {}, {relief}});
  g.step(tickRate);
  check(g.t.find(relief)->workplace == first && g.t.find(relief)->agreement.quota == 10,
        "recalled cutter continued to reserve uncut timber");
}

void finalLog() {
  Game g;
  g.spawn(Market, {0, -9});
  g.spawn(Farm, {-8, -8});
  g.step(tickRate);
  auto &client = const_cast<TownView &>(g.t).families[1 - g.r().family];
  client.policy.fuel = 3;
  const int source = g.w.nearest(-1, g.side.capital, Tree);
  const int cutter = g.t.adults[1].id;
  g.w.objects[source].amount = 15;
  g.send({Verb::Target, 0, source, {}, {cutter}});
  g.personal(Job::Auto);
  g.step(tickRate);
  const auto &a = g.r().agreement;
  check(a.client == client.id && a.quota == 1 && a.coins == a.price && client.held == a.price &&
            client.coins == 18 - a.price && g.t.find(cutter)->agreement.quota == 14,
        "household paid for timber already assigned to a manual crew");
  g.stop();
  check(client.coins == 18 && !client.held && g.t.find(cutter)->agreement.quota == 14,
        "cancelled commission changed the manual contract or kept the buyer's money");
}

void plantingCrews(int meals, int expected) {
  World world(config(), [](World &w) {
    village(w);
    auto at = w.sides[0].capital;
    for (int i = 0; i < 5; ++i)
      w.spawn(Farm, 0, at + Point{-15.f + 6.f * i, 15});
    for (int i = 0; i < 96; ++i)
      w.spawn(Worker, 0, at + Point{-20.f + float(i % 8), -5.f + float(i / 8)});
  });
  world.sides[0].stock[0] = meals;
  Community host(world);
  for (int tick = 0; tick < tickRate; ++tick)
    host.step();
  const auto &t = host.view(0);
  int reserved = 0;
  for (const auto &r : t.adults)
    if (r.job == Job::Sow) {
      check(r.agreement.active() && world.objects[r.workplace].field.sower == r.id &&
                r.agreement.craft.inputs[r.agreement.good] == 1,
            "a planting shift did not reserve its own field and seed");
      ++reserved;
    }
  check(reserved == expected, "planting crews ignored the next meal");
}

enum class RouteEnd { Delivered, TooPoor, Recalled, CourierLost, BuyerLost, HouseLost };
void homeDelivery(RouteEnd outcome) {
  Village g;
  g.keepBystanders = true;
  g.spawn(Barracks, {10, -11});
  g.town.armoury[Resource::Sword] = 1;
  int other = 1 - g.r().family;
  auto &buyer = g.town.families[other];
  int guard = 0;
  for (const auto &r : g.t.adults)
    if (r.family == other && jobAllowed(Job::Watch, g.w.personSeed(r.id)))
      guard = r.id;
  check(guard > 0, "missing watch volunteer");
  g.send({Verb::Assign, int(Job::Watch), 0, {}, {guard}});
  g.until([&] { return g.w.objects[guard].kind == Guard; });
  for (const auto &r : g.t.adults)
    if (r.family == other && r.id != guard)
      g.w.objects[r.id].hp = 0;
  g.step();
  // Only a sentry remains in the buyer's house. A working neighbour
  // can deliver food without pulling the sentry off the watch.
  auto &courier = g.town.families[g.r().family];
  Command appoint{Verb::Leadership, int(LeadershipOrder::Appoint), g.id};
  appoint.serial = g.t.leader.serial;
  g.send(appoint);
  Command tax{Verb::Leadership, int(LeadershipOrder::Tax), 30};
  tax.serial = g.t.leader.serial;
  g.send(tax);
  const int courierHome = courier.id, levy = courier.civic.levy;
  courier.policy.trade = Shopping::Open;
  courier.pantry = 8;
  courier.firewood = 2;
  buyer.policy.trade = Shopping::BuyOnly;
  buyer.policy.meals = 3;
  buyer.pantry = 0;
  const int price = g.t.market.price[Food];
  if (outcome == RouteEnd::TooPoor)
    buyer.coins = price;
  g.purse = coins(g.w, g.host);
  int money = buyer.coins, purse = courier.coins, earned = g.r().earned;
  int food = g.side.stock[0], gold = g.side.stock[3], id = buyer.id;
  const int dispatchTick = g.w.tick;
  g.send({Verb::Release, 0, 0, {}, {g.id}});
  g.step(tickRate);
  const auto &v = g.r().visit;
  if (outcome == RouteEnd::TooPoor) {
    check(!v.buyer && buyer.coins == money && !buyer.pantry && courier.civic.levy == levy,
          "unfunded delivery fee");
    return;
  }
  check(v.action == Allocation::Restock && v.buyer == id && v.destination == g.stall &&
            v.payment == 3 * price + 1 && buyer.coins == money - v.payment && g.side.stock[0] == food - 3 &&
            !g.u.load && !buyer.pantry && g.t.provisions(g.w)[other].meals.incoming == 3,
        "wrong buyer or remote delivery");
  g.until([&] { return v.returning; });
  check(g.u.load == 3 && v.destination == buyer.house && !buyer.pantry && courier.coins == purse &&
            courier.civic.levy == levy &&
            g.side.stock[3] == gold,
        "market credited either party before delivery");
  World mirror(config(), [](World &empty) { empty.managed = true; });
  TownView ledger;
  auto packet = snapshot(g.w, g.t, 0);
  wire::Reader reader(packet.data);
  receiveView(reader, mirror, ledger, 0);
  check(ledger.find(g.id)->visit == v && mirror.objects[g.id].load == 3, "lost courier in transit");
  if (outcome == RouteEnd::Delivered) {
    auto invalid = g.t;
    invalid.find(g.id)->visit.payment = 0;
    auto unpaid = snapshot(g.w, invalid, 0);
    bool rejected = false;
    try {
      wire::Reader bad(unpaid.data);
      receiveView(bad, mirror, ledger, 0);
    } catch (const wire::Error &) {
      rejected = true;
    }
    check(rejected, "unfunded third-party grocery delivery accepted by guest");
    g.until([&] { return g.u.inside == buyer.house; }, Community::day / (2 * tickRate));
    check(!buyer.pantry, "delivered before unloading");
    g.until([&] { return !v.active(); });
    // The walk to a second household can straddle the sentry's pay day.
    // Reconcile that wage separately from the grocery receipt.
    int watchPay = 0;
    for (const auto &e : g.t.history)
      if (e.reason == Entry::Wages && e.resident == guard && e.tick > dispatchTick)
        watchPay += e.coins;
    check(buyer.pantry == 3 && g.side.stock[0] == food - 3 && g.side.stock[3] == gold + 3 * price - watchPay &&
              courier.coins == purse + 1 && g.r().earned == earned + 1,
          "wrong grocery fee settlement");
    check(courier.civic.levy == levy + 30, "tax only the one-coin delivery wage after unloading");
    return;
  }
  if (outcome == RouteEnd::Recalled) {
    g.stop();
    g.stop();
  } else {
    int lost = outcome == RouteEnd::CourierLost ? g.id
               : outcome == RouteEnd::BuyerLost ? guard
                                                : buyer.house;
    g.w.objects[lost].hp = 0;
    g.step();
  }
  check(g.side.stock[0] == food && g.side.stock[3] == gold, "failed delivery lost public goods");
  if (auto *home = g.t.household(courierHome))
    check(home->civic.levy == levy, "tax on a failed delivery");
  if (outcome == RouteEnd::BuyerLost)
    check(!g.t.household(id) && g.family().coins == purse + money, "buyer refund missed the estate");
  else
    check(g.t.household(id)->coins == money && !g.t.household(id)->pantry, "wrong refund beneficiary");
}

enum class Planting { Excess, Reserve, CropReserve, Sale, Field, Assigned };
void grainBudget(Planting order) {
  Village g;
  g.town.granary[Wheat] = g.town.granary[Barley] = g.town.granary[Peas] = 48;
  g.side.stock[0] = 10;
  int field = g.spawn(Farm, {-11, -8});
  g.send({Verb::Pledge, int(Job::Sow), 5});
  if (order == Planting::Reserve)
    g.send({Verb::Reserve, int(Food), 250});
  if (order == Planting::CropReserve)
    g.send({Verb::Reserve, int(Peas), 80});
  if (order == Planting::Sale) {
    g.town.granary[Peas] = 8;
    g.send({Verb::Sell, int(Peas), 12, {}, {g.stall}});
  }
  if (order == Planting::Field)
    g.send({Verb::CropPlan, int(Peas), field});
  if (order == Planting::Assigned)
    g.set(Job::Sow);
  else
    g.send({Verb::Release, 0, 0, {}, {g.id}});
  g.step(tickRate);
  if (order == Planting::Excess)
    check(g.r().job == Job::Cook, "planted more surplus instead of cooking");
  else
    check(g.r().job == Job::Sow && (order != Planting::Field || g.r().workplace == field) &&
              (order == Planting::Assigned || order == Planting::Reserve || g.r().agreement.good == Peas),
          "blocked a requested crop or food reserve");
}

void disabledForge() {
  Village g;
  g.spawn(Forge, {-14, -2});
  g.spawn(Barracks, {10, -11});
  g.side.stock[1] = 0;
  g.side.ore = 16;
  g.town.war.declarations = 1;
  g.send({Verb::WatchPlan, int(WatchRule::Guards), 2});
  g.send({Verb::TradePolicy, 1});
  g.set(Job::Trade);
  int stock = g.host.exchange().stock[Sword];
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  int quantity = g.r().agreement.quota;
  check(g.r().agreement.good == Sword && quantity > 0 && quantity <= 2 &&
            g.host.exchange().stock[Sword] == stock - quantity && !g.t.armoury[Resource::Sword],
        "equipment was not reserved at the post");
  g.send({Verb::TradePolicy, 0});
  g.until([&] { return g.side.trips == 1; }, 42);
  check(g.t.armoury[Resource::Sword] == quantity && !g.w.count(0, Guard) && g.t.market.office.spent > 0,
        "equipment order did not pay or spawned a soldier");
}
} // namespace

int main() {
  votes();
  bottlenecks();
  relief(false);
  relief(true);
  kitchenImport(false);
  kitchenImport(true);
  noSupplier();
  fundedCart();
  partialSupplies();
  offer(false);
  offer(true);
  paidPassage();
  emergencyKitchen();
  sowingShare(Harvest::Normal);
  sowingShare(Harvest::Inherited);
  sowingShare(Harvest::LastUnit);
  sowingShare(Harvest::Destroyed);
  farmPriority(6, 170, Farm);
  farmPriority(160, 170, House);
  farmPriority(6, 170, Tower, true);
  // At 28 mouths, 70 meals cover two rounds but not three.
  farmPriority(70, spec(Farm).cost[1], Farm);
  farmPriority(70, 170, House);
  farmTimber(false);
  farmTimber(true);
  sharedSource();
  finalLog();
  plantingCrews(0, 4);
  plantingCrews(320, 3);
  for (auto outcome : {RouteEnd::Delivered, RouteEnd::TooPoor, RouteEnd::Recalled, RouteEnd::CourierLost,
                       RouteEnd::BuyerLost, RouteEnd::HouseLost})
    homeDelivery(outcome);
  for (auto order : {Planting::Excess, Planting::Reserve, Planting::CropReserve, Planting::Sale,
                     Planting::Field, Planting::Assigned})
    grainBudget(order);
  disabledForge();
  std::puts("Verified household votes, relief carts, sale lots, couriers, planting, crop shares, cooking "
            "and kits.");
}
