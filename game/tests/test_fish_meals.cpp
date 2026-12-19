#include "town_fixture.hpp"
#include "play/hand_prompt.hpp"

using namespace town_test;

namespace {
using Resource::Fish;
using Resource::Food;
using Resource::Wheat;
using Resource::Wood;

struct Kitchen : Game {
  TownView &town = const_cast<TownView &>(t);
  Inventory &raw = town.granary;
  Kitchen() {
    keepBystanders = true;
    step(tickRate);
    raw = {};
    for (const auto &f : t.families) {
      Command c{Verb::Household, int(HouseRule::Trade), int(Shopping::Closed), {}, {f.house}};
      c.serial = f.id;
      send(c);
    }
  }
  bool guestCanRead() const {
    World guest(config(), [](World &v) { v.managed = true; });
    TownView view;
    auto msg = snapshot(w, t, 0);
    wire::Reader read(msg.data);
    try {
      receiveView(read, guest, view, 0);
    } catch (const wire::Error &) {
      return false;
    }
    check(view.granary == raw && view.heldCoins == t.heldCoins && view.heldMeals == t.heldMeals &&
              view.find(id)->agreement == r().agreement && view.counter.crop == t.counter.crop &&
              view.counter.timber == t.counter.timber && view.mealsCooked == t.mealsCooked,
          "private kitchen terms changed in transit");
    return true;
  }
  void input(int buttons = 0) {
    send({Verb::Direct, buttons, id, {0, -.21f}});
    step();
  }
  std::string prompt() const {
    auto focus = focusAt(w, u, 0, -.21f);
    check(focus.site == side.base, "cook facing hall");
    return handPrompt(w, t, u, focus).caption;
  }
};

void seedsAndFuel() {
  Kitchen g;
  int farm = g.spawn(Farm, {0, -9});
  g.raw[Fish] = 6;
  check(!crop(Fish) && !cropInfo(Fish).yield && ingredient(Fish), "fish cannot grow on land");
  check(!g.host.request(0, {Verb::CropPlan, int(Fish), farm}).empty(), "fish accepted as seed");
  int meals = g.side.stock[0];
  g.set(Job::Sow);
  g.step(4 * tickRate);
  check(!g.r().agreement.active() && !g.w.objects[farm].field.sower &&
            g.raw[Fish] == 6 && g.side.stock[0] == meals,
        "raw fish sown or served as a cooked meal");
  check(g.guestCanRead(), "fish stock rejected by joining player");
  g.raw[Wood] = 1;
  check(!g.guestCanRead(), "accepted timber in the granary");
  g.raw[Wood] = 0;
  g.side.stock[1] = 0;
  g.set(Job::Cook);
  g.step(2 * tickRate);
  check(!g.r().agreement.active() && g.raw[Fish] == 6, "fish cannot fuel the fire");
  g.raw[Wheat] = 7;
  g.until([&] { return g.r().agreement.active(); });
  check(g.r().agreement.craft.inputs[Wheat] == 6 && g.raw[Wheat] == 1 && g.raw[Fish] == 6,
        "fresh catch blocked the husk recipe");
  g.stop();
  g.set(Job::Sow);
  g.until([&] { return g.r().job == Job::Sow && g.r().agreement.active(); });
  auto &plan = g.town.find(g.id)->agreement;
  check(plan.good == Wheat && g.guestCanRead(), "valid seed contract absent from guest");
  plan.good = Fish;
  plan.craft.inputs[Wheat] = 0;
  plan.craft.inputs[Fish] = 1;
  check(!g.guestCanRead(), "a spoofed fish planting contract passed guest validation");
}

void contract() {
  Kitchen g;
  g.send({Verb::Charter, int(Charter::Wages)});
  g.raw[Wheat] = 22;
  g.raw[Fish] = 3;
  const int gold = g.side.stock[3], logs = g.side.stock[1], savings = g.family().coins;
  g.side.stock[0] = 0;
  auto start = [&] {
    g.set(Job::Cook);
    g.until([&] { return g.r().job == Job::Cook && g.r().agreement.active(); });
    const auto &inputs = g.r().agreement.craft.inputs;
    check(inputs[Fish] == 3 && inputs[Wood] == 1 && mealYield(inputs) == 6 && g.raw[Wheat] == 22 &&
              !g.raw[Fish] && !g.side.stock[0] && g.side.stock[1] == logs - 1 &&
              g.t.heldCoins == 2 && g.side.stock[3] == gold - 2,
          "reserving a fresh catch and cook pay");
  };
  start();
  check(g.guestCanRead(), "cooking contract rejected on wire");
  auto &reserved = g.town.find(g.id)->agreement.craft.inputs;
  reserved[Wood] = 0;
  check(!g.guestCanRead(), "a fish batch cannot burn its own stalks");
  reserved[Wood] = 1;
  reserved[Wheat] = 4;
  check(!g.guestCanRead(), "double batch accepted as one");
  reserved[Wheat] = 0;
  g.stop();
  check(g.raw[Fish] == 3 && g.side.stock[1] == logs && !g.side.stock[0] && !g.t.mealsCooked &&
            !g.t.heldCoins && g.side.stock[3] == gold && g.family().coins == savings,
        "interrupted cook lost fish, fuel or wages");
  start();
  g.step(tickRate);
  check(g.t.war.demand[warIndex(Food)].arriving == 6 && !g.side.stock[0],
        "planned meals missing or credited before completion");
  g.until([&] { return g.t.mealsCooked > 0; });
  // A standing appointment can reserve the next grain batch in the
  // completion tick. End that shift before checking the first wage.
  g.stop();
  check(g.raw[Wheat] == 22 && g.t.mealsCooked == 6 && g.side.stock[0] == 6 &&
            g.family().coins == savings + 2 &&
            !g.t.heldCoins && g.logged(Entry::Cooked) && g.logged(Entry::Wages),
        "meal count or settled wage wrong");
}

void emergencyShare() {
  Kitchen g;
  g.side.stock = {0, 1, 0, 0};
  g.purse = coins(g.w, g.host);
  g.raw[Fish] = 3;
  auto &family = g.town.families[g.r().family];
  family.pantry = 1;
  const int pantry = g.family().pantry;
  g.set(Job::Cook);
  g.until([&] { return g.r().agreement.active(); });
  check(g.r().agreement.share && !g.t.heldCoins && !g.t.heldMeals, "fabricated emergency pay");
  g.step(tickRate);
  check(g.t.war.demand[warIndex(Food)].arriving == 5, "kitchen forecast included household pay");
  g.until([&] { return g.t.mealsCooked > 0; });
  check(g.t.mealsCooked == 6 && g.side.stock[0] == 5 && g.family().pantry == pantry + 1 &&
            !g.raw[Fish] && !g.side.stock[1] && g.r().services == 1 && g.logged(Entry::Rations),
        "cook's household share was not deducted");
  g.send({Verb::Hold, 0, 0, {}, {g.id}});
  g.until([&] { return g.logged(Entry::Consumed); }, 32);
  check(!family.hunger && !family.pantry && g.side.stock[0] == 5,
        "the household could not eat its portion at the next meal");
}

void counter() {
  Kitchen g;
  g.raw[Fish] = 3;
  g.step();
  g.send({Verb::Possess, 0, g.id});
  const auto &hall = g.w.objects[g.side.base];
  g.u.p = g.u.prev = g.u.anchor = hall.p + Point{0, -hall.radius() - .81f};
  g.u.angle = g.u.lastAngle = 0;
  g.w.rebuild();
  int logs = g.side.stock[1];
  g.side.stock[1] = 0;
  g.input();
  check(g.prompt().find("timber") != std::string::npos, "missing fish fuel not explained");
  g.input(drive::Use);
  check(!g.r().agreement.active() && g.raw[Fish] == 3, "unfunded recipe started at the hall");
  g.side.stock[1] = logs;
  g.input();
  auto caption = g.prompt();
  check(g.t.counter.crop == Fish && g.t.counter.timber && g.guestCanRead() &&
            caption.find("6 meals") != std::string::npos && caption.find("3 Fish") != std::string::npos &&
            caption.find("1 timber") != std::string::npos, "wrong quote at the hall");
  g.town.counter.timber = false;
  check(!g.guestCanRead(), "impossible fish quote accepted");
  g.town.counter.timber = true;
  g.input(drive::Use);
  check(g.r().agreement.craft.inputs[Fish] == 3 && !g.raw[Fish], "wrong first-person inputs");
  g.input();
  check(g.raw[Fish] == 3 && g.side.stock[1] == logs && !g.t.mealsCooked, "first-person cancel failed");
  for (int tick = 0; tick < 7 * tickRate && !g.t.mealsCooked; ++tick)
    g.input(drive::Use);
  check(g.t.mealsCooked == 6 && !g.raw[Fish] && g.side.stock[1] == logs - 1 && g.guestCanRead(),
        "first-person cook did not settle");
}

void freight() {
  Kitchen g;
  const int stall = g.spawn(Market, {0, -9});
  g.send({Verb::Charter, int(Charter::Wages)});
  g.side.stock[0] = 42;
  g.step(tickRate);
  check(g.t.market.wanted[Fish] == 3, "raw demand for six meals");
  TradeOffice tax{g.id, TradePolicy::Tax};
  check(tax.tax(Fish, 20) == 0 && tax.tax(Wood, 20) == 2, "food levy exemption");
  const int starting = g.host.exchange().stock[Fish], price = 3 * g.t.market.postBuy[Fish];
  const int gold = g.side.stock[3], wages = g.family().coins;
  g.send({Verb::Buy, int(Fish), 3, {}, {stall}});
  g.set(Job::Trade);
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  check(g.u.load == price && g.host.exchange().stock[Fish] == starting - 3 &&
            g.u.cargo == Resource::Gold && !g.raw[Fish] && g.guestCanRead(),
        "fish order lacks physical import reservation");
  g.step(tickRate);
  check(!g.t.market.wanted[Fish] && !g.raw[Fish] && !g.t.war.demand[warIndex(Food)].arriving,
        "ordered twice or counted raw imports as meals");
  g.until([&] { return g.r().agreement.stage == Delivery::Returning; }, 40);
  check(g.u.cargo == Fish && g.u.load == 3 && !g.raw[Fish], "fish teleported to stores");
  g.until([&] { return g.side.trips == 1; }, 40);
  check(g.raw[Fish] == 3 && !g.t.textiles.stock[Fish] && g.side.stock[3] == gold - price - 3 &&
            g.family().coins == wages + 3 && g.logged(Entry::Imported), "trade proceeds or fish misplaced");
  g.set(Job::Cook);
  g.until([&] { return g.t.mealsCooked > 0; });
  check(!g.raw[Fish] && g.side.stock[0] == 48 && !g.t.market.wanted[Fish],
        "imported fish did not meet demand after cooking");
}
void privateStock() {
  Kitchen g;
  g.spawn(Market, {0, -9});
  g.raw[Fish] = 3;
  g.step(tickRate);
  const int home = g.family().house;
  auto order = [&](Allocation mode) {
    return Command{Verb::Allocate, int(Fish), int(mode), {}, {g.id, home}, false, 3};
  };
  auto move = [&](Allocation mode) {
    g.send(order(mode));
    g.until([&] { return !g.r().visit.active(); });
  };
  move(Allocation::ProvisionHome);
  check(!g.raw[Fish] && g.t.chest(home)->stock[Fish] == 3 &&
            !g.host.request(0, order(Allocation::StockPantry)).empty(),
        "raw fish bypassed kitchen at home");
  move(Allocation::Withdraw);
  check(!g.t.chest(home)->stock[Fish] && g.r().possessions[Fish] == 3,
        "personal catch not withdrawn from chest");
  g.send({Verb::TradeOffice, int(TradeOrder::Appoint), g.t.adults[1].id});
  g.send({Verb::TradeOffice, int(TradeOrder::Domestic), int(TradePolicy::Tax)});
  g.send({Verb::Reserve, int(Fish), 3});
  const int value = 3 * g.t.market.price[Fish];
  const int purse = g.family().coins, treasury = g.side.stock[3];
  g.send(order(Allocation::Sell));
  check(g.r().visit.payment == value && !g.r().visit.levy && !g.raw[Fish] && !g.r().possessions[Fish] &&
            g.side.stock[3] == treasury - value && g.family().coins == purse && g.guestCanRead(),
        "untaxed sale skipped private cargo or payment escrow");
  g.until([&] { return !g.r().visit.active(); });
  check(g.raw[Fish] == 3 && g.family().coins == purse + value && !g.t.market.office.collected,
        "town buyer kept household proceeds");
}

void fishingTown() {
  Kitchen g;
  g.w.config.slots[1].seat = Seat::Normal;
  int stall = g.w.spawn(Market, 1, {22, -7});
  g.w.spawn(Farm, 1, {30, 12});
  auto &seller = const_cast<TownView &>(g.host.view(1));
  auto &stock = g.w.sides[1].stock;
  stock[0] = 42;
  stock[2] = 40;
  seller.granary[Fish] = 10;
  seller.adults.front().possessions[Fish] = 20;
  check(g.host.request(1, {Verb::TradePolicy, 1}).empty(), "enable coastal market");
  g.step(tickRate);
  const auto &lot = seller.market.listings[1];
  check(lot.serial && lot.market == stall && lot.good == Fish && lot.quantity == 7 &&
            seller.granary[Fish] == 3 && !g.t.market.listings[1].serial,
        "town did not retain the next batch or leaked an undiscovered sale");
  stock[0] = 30;
  g.step(tickRate);
  check(!lot.serial && seller.granary[Fish] == 10 && seller.adults.front().possessions[Fish] == 20,
        "kitchen could not recall a public surplus or confiscated a private catch");
}

void emergencyFreight(bool recall) {
  Kitchen g;
  g.spawn(Market, {0, -9});
  g.spawn(Farm, {-2, 11});
  const int foreign = g.w.spawn(Market, 1, g.side.capital + Point{15, -3});
  auto &seller = const_cast<TownView &>(g.host.view(1));
  seller.granary[Fish] = 3;
  check(g.host.request(1, {Verb::Offer, int(Fish), 3, {}, {foreign}, false, 1}).empty() &&
            !seller.granary[Fish] && g.t.market.listings[1].good == Fish, "reserve sale at seller's stall");
  // Miss a meal with no edible berries and no grain available at the post.
  auto &post = const_cast<Exchange &>(g.host.exchange());
  for (auto item : ingredients)
    post.stock[item] = 0;
  post.stock[Food] = g.side.stock[0] = 0;
  for (auto &f : g.town.families)
    f.pantry = 0;
  for (int id : g.w.sources)
    if (g.w.objects[id].kind == Berries)
      g.w.objects[id].amount = g.w.objects[id].hp = 0;
  g.w.rebuild();
  g.step(15 * tickRate);
  g.send({Verb::Hold, 0, 0, {}, {g.id}});
  g.step(15 * tickRate);
  check(g.t.families[0].hunger > 0 && !g.side.stock[0] && g.t.market.wanted[Fish] >= 3,
        "household hunger did not reach the market");
  const int cook = g.t.adults[1].id;
  g.send({Verb::TradeOffice, int(TradeOrder::Appoint), g.id});
  g.send({Verb::TradeOffice, int(TradeOrder::Foreign), int(TradePolicy::Tax)});
  g.send({Verb::Assign, int(Job::Cook), 0, {}, {cook}});
  g.set(Job::Trade);
  g.send({Verb::Reserve, int(Resource::Gold), 94});
  g.send({Verb::TradePolicy, 1});
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  check(g.r().agreement.good == Fish && g.r().agreement.partner == 1 && g.r().agreement.quota == 3 &&
            g.u.load == 3 && g.side.stock[3] == 94 && !seller.market.listings[1].serial,
        "automatic relief ignored the affordable fishing town");
  g.send({Verb::TradePolicy, 0});
  g.step(tickRate);
  check(!g.raw[Fish] && !g.t.war.demand[warIndex(Food)].arriving, "offered raw catch counted as meals");
  if (recall) {
    g.stop();
    g.stop();
    g.until([&] { return !g.u.load; });
    check(seller.granary[Fish] == 3 && !seller.market.listings[1].serial && !g.raw[Fish] &&
              !g.side.trips && !g.t.heldCoins && g.side.stock[3] == 100,
          "returning a cancelled sale duplicated the catch or lost its owner");
    return;
  }
  g.until([&] { return g.side.trips == 1; }, 40);
  check(g.w.sides[1].earned == 3 && !seller.granary[Fish] && g.t.market.office.spent == 3 &&
            !g.t.mealsCooked, "seller payment or imported stock wrong");
  g.until([&] { return g.t.mealsCooked > 0; }, 110);
  check(!g.raw[Fish] && g.t.mealsCooked == 6, "relief was never cooked");
}
} // namespace

int main() {
  seedsAndFuel();
  contract();
  emergencyShare();
  counter();
  freight();
  privateStock();
  fishingTown();
  emergencyFreight(true);
  emergencyFreight(false);
  std::puts("Fish kitchen, crew stores, counter, contracts, freight, ingredients and ledger verified");
}
