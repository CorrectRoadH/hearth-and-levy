#include "town_fixture.hpp"
using namespace town_test;

namespace {
using enum WarStage;
using WarOrder::Approve, WarOrder::Recall, WarOrder::Delegate, WarOrder::Consult, WarOrder::Defend;
Settings seats(bool bot, bool fog) {
  auto s = config();
  if (bot)
    s.slots[1].seat = Seat::Normal;
  s.fog = fog;
  return s;
}

// Minimal two-town economy with a detached, unguarded supply depot. Seed
// an existing watch to isolate decisions. The multiplayer test starts
// from civilians and goes through the full contract and training chain.
void layout(World &w) {
  w.managed = true;
  for (int i = 2; i < players; i++)
    w.sides[i].defeated = 0;
  for (int i = 0; i < 2; i++) {
    auto &side = w.sides[i];
    side.capital = {i ? 46.f : -46.f, 0};
    side.stock = {220, 240, i ? 0 : 9, 180};
    side.base = w.spawn(Town, i, side.capital);
    for (int h = 0; h < 3; h++)
      w.spawn(House, i, side.capital + Point{-9.f, 7.f * (h - 1)});
    w.spawn(Market, i, side.capital + Point{0, 10});
    w.spawn(Farm, i, side.capital + Point{0, -10});
  }
  w.spawn(Depot, 0, {-19, 0});
  w.spawn(Worker, 0, {-40, -5});
  for (int n = 0; n < 6; n++) {
    auto &u = w.objects[w.spawn(n >= 4 ? Bowman : Guard, 1, {38.f + 2 * (n % 3), -3.f + 6 * (n / 3)})];
    while (!jobAllowed(Job::Archer, u.appearance))
      ++u.appearance;
  }
}

struct Scene {
  World w;
  Community host;
  const TownView &t;
  const WarCouncil &c;
  Scene(bool bot = true, bool fog = false, World::Layout place = layout)
      : w(seats(bot, fog), place), host(w), t(host.view(1)), c(t.war) {
    // Keep test actors in their existing jobs, paying ordinary watch wages.
    for (auto &r : const_cast<TownView &>(t).adults) {
      r.choice = r.job = w.objects[r.id].kind == Guard ? Job::Watch : Job::Archer;
      r.nextPay = Community::day / 4;
    }
    for (int i = 0; i < 2; i++)
      check(host.request(i, {Verb::TradePolicy, 0}).empty(), "disable imports");
    check(host.request(1, {Verb::Plan, int(Tower), 0, {57, -10}}).empty(), "queue stone project");
  }
  void seconds(int n) {
    for (int i = 0; i < n * tickRate; i++)
      host.step();
  }
  void waitFor(WarStage stage, int n) {
    for (int i = 0; i < n && c.stage != stage && !w.finished(); ++i)
      seconds(1);
    if (c.stage != stage)
      std::fprintf(stderr,
                   "tick=%d stage=%d block=%d wanted=%d votes=%d sent=%d left=%d outcome=%d target=%d\n",
                   w.tick, int(c.stage), int(c.block), int(stage), c.demand[2].support, c.sent, c.away,
                   int(c.outcome), c.rival);
    check(c.stage == stage, "campaign stage");
  }
  std::string order(WarOrder action, int serial = 0) {
    Command cmd{Verb::War, int(action)};
    cmd.serial = serial;
    wire::Writer msg(wire::Message::Order);
    msg.command(cmd);
    wire::Reader reader(msg.data);
    auto copy = reader.command();
    reader.finish();
    return host.request(1, copy);
  }
  void roundTrip() {
    for (int seat = 0; seat < 2; ++seat) {
      World mirror(w.config, [](World &empty) { empty.managed = true; });
      TownView ledger;
      const auto &v = host.view(seat);
      auto packet = snapshot(w, v, seat);
      wire::Reader reader(packet.data);
      receiveView(reader, mirror, ledger, seat);
      check(ledger.war == v.war && ledger.families == v.families && ledger.adults == v.adults,
            "private council snapshot");
      if (!seat)
        check(!ledger.war.declarations && ledger.war.sent == 0, "leaked attacking ledger");
      check(!mirror.sides[1 - seat].base && !mirror.sides[1 - seat].stock[0],
            "foreign reserves replicated");
    }
  }
};
void abundance() {
  Scene s;
  s.w.sides[1].stock[2] = 500;
  s.seconds(240);
  check(!s.c.declarations && s.c.stage == Peace, "well supplied town marched on old timer");
  Scene shortfall;
  shortfall.seconds(22);
  shortfall.w.sides[1].stock[2] = 160;
  shortfall.seconds(180);
  check(!shortfall.c.declarations, "brief shortfall triggered war");
}
void emptyKitchen(Scene &s) {
  auto &t = const_cast<TownView &>(s.t);
  auto &side = s.w.sides[1];
  side.stock[0] = 0;
  side.stock[2] = 120;
  for (auto &f : t.families)
    f.pantry = 0;
  for (auto &h : t.homes)
    h.stock[Resource::Food] = 0;
  for (auto &r : t.adults)
    r.possessions[Resource::Food] = 0;
  for (auto g : crops)
    t.granary[g] = 0;
}
void famine() {
  Scene s;
  emptyKitchen(s);
  auto &t = s.t;
  auto &side = s.w.sides[1];
  int before = coins(s.w, s.host);
  s.waitFor(Muster, 110);
  check(s.c.reason == Resource::Food && s.c.cause()->majority(int(t.families.size())) && !side.stock[0] &&
            s.c.sent > 1 && side.stock[3] <= 180 - s.c.sent * WarCouncil::marchPay,
        "a failed harvest did not fund a food expedition");
  check(before == coins(s.w, s.host), "coin provisioning created money");
  s.waitFor(Recover, 100);
  check(s.c.delivered > 0 && s.c.outcome == WarOutcome::Captured, "food never arrived home");
}
void control() {
  Scene s(false, true);
  check(!s.order(Approve).empty() && !s.order(WarOrder::Count).empty(), "invalid war command");
  check(!s.host.request(1, {Verb::War, int(Delegate), 0, {}, {s.t.adults.front().id}}).empty(),
        "forged group");
  s.waitFor(Petition, 100);
  check(s.c.block == WarBlock::Consent && s.c.rival < 0 && !s.c.declarations, "consultation bypassed fog");
  s.roundTrip();
  int serial = s.c.serial;
  check(s.order(Approve, serial).empty(), "send scout");
  s.waitFor(Scout, 4);
  check(s.c.away == 1 && !s.c.declarations, "scout declared war");
  s.waitFor(Petition, 90);
  check(s.c.rival == 0 && s.c.site == Depot && !s.c.approved && s.c.serial != serial,
        "scout failed to bring back a report");
  check(!s.order(Approve, serial).empty(), "stale scout order authorised war");
  check(s.order(Defend).empty(), "defend");
  s.seconds(6);
  check(!s.c.declarations && s.c.block == WarBlock::DefenceOnly, "defend policy ignored");
  check(s.order(Consult).empty() && s.order(Approve, s.c.serial).empty(), "consent to identified campaign");
  s.waitFor(Muster, 4);
  s.roundTrip();
  check(s.order(Recall, s.c.serial).empty(), "recall party");
  s.waitFor(Recover, 30);
  check(s.c.outcome == WarOutcome::Recalled && !s.c.carried && !s.host.view(0).war.threatened(),
        "recall did not end war");
}
void raid(bool interception) {
  Scene s;
  auto victim = s.w.sides[0].base;
  auto &other = const_cast<TownView &>(s.host.view(0));
  s.seconds(1);
  auto *home = other.chest(other.families.front().house);
  check(home != nullptr, "missing home");
  home->stock[Resource::Stone] = 13;
  auto market = s.w.nearest(0, s.w.sides[0].capital, Market);
  Command lot{Verb::Offer, int(Resource::Stone), 2, {}, {market}};
  lot.rate = 2;
  check(s.host.request(0, lot).empty(), "escrow lot");
  const auto coinTotal = coins(s.w, s.host);
  s.waitFor(Muster, 89);
  check(s.c.declarations == 1 && s.c.sent == 4 && s.c.ready == 2, "muster did not reserve defenders");
  check(!s.t.market.listings[0].serial && other.war.incoming[1].good == Resource::Stone,
        "embargo or warning");
  check(s.w.sides[1].stock[0] == 220 - s.c.sent, "unfunded march");
  s.waitFor(March, 12);
  s.waitFor(Return, 60);
  s.roundTrip();
  const auto taken = s.c.carried;
  check(taken > 0 && taken <= 7 && s.w.sides[0].stock[2] + taken == 7, "overdraft or free plunder");
  check(!s.w.sides[1].stock[2] && s.c.delivered == 0, "goods teleported home");
  check(other.market.listings[0].quantity == 2 && s.t.market.listings[0].quantity == 2,
        "escrow raided or embargo stuck");
  check(other.chest(other.families.front().house)->stock[Resource::Stone] == 13 && s.w.valid(victim),
        "private stores raided");
  int carriers = 0;
  for (auto &r : s.t.adults)
    if (r.post.spoils) {
      carriers += r.post.spoils;
      check(!s.host.request(1, {Verb::Possess, 0, r.id}).empty(), "possessed courier lost cargo");
      check(!s.host.request(1, {Verb::Stop, 0, 0, {}, {r.id}}).empty(), "overwrote delivery");
      if (interception)
        s.w.objects[r.id].hp = 0;
    }
  check(carriers == taken, "cargo has no carriers");
  s.waitFor(Recover, 80);
  s.roundTrip();
  int expected = interception ? 0 : taken;
  check(s.c.delivered == expected && s.w.sides[1].stock[2] == expected,
        "death or delivery duplicated goods");
  check(coinTotal == coins(s.w, s.host), "wages created money");
  s.seconds(45);
  check(s.c.declarations == 1 && !other.war.threatened(), "cooldown failed");
}
std::string settle(Scene &s, int player, int rival, int tick) {
  Command order{Verb::War, int(WarOrder::Settle), rival};
  order.serial = tick;
  wire::Writer msg(wire::Message::Order);
  msg.command(order);
  wire::Reader reader(msg.data);
  auto copy = reader.command();
  reader.finish();
  return s.host.request(player, copy);
}

void treaty(bool failure, bool afterPickup) {
  Scene s;
  auto &stock = s.w.sides[0].stock[2];
  stock = 60;
  s.waitFor(Muster, 90);
  auto n = s.host.view(0).war.incoming[1];
  check(n.good == Resource::Stone && n.quantity > 0 && n.quantity <= WarCouncil::termsLimit &&
            n.secondsLeft(s.w.tick) == 18,
        "invalid provisions in war notice");
  s.roundTrip();
  check(!settle(s, 1, 1, n.tick).empty() && !settle(s, 1, 0, n.tick).empty() &&
            !settle(s, 0, 1, n.tick - 1).empty() && !settle(s, 0, players, n.tick).empty(),
        "outsider or stale terms accepted");
  int initial = stock;
  stock = n.quantity - 1;
  check(!settle(s, 0, 1, n.tick).empty() && stock == n.quantity - 1, "overdrawn settlement");
  stock = initial;
  check(settle(s, 0, 1, n.tick).empty(), "funded terms refused");
  const auto &defence = s.host.view(0).war;
  const auto &terms = defence.treaties[1];
  check(terms.good == n.good && terms.quantity == n.quantity && terms.handover == Handover::Reserved &&
            terms.until == s.w.tick + 2 * Community::day && terms.secondsLeft(s.w.tick) == 240 &&
            defence.demand[warIndex(n.good)].available == stock && !s.c.treaties[0].until,
        "signed terms did not update the supplying town exclusively");
  check(!settle(s, 0, 1, n.tick).empty() && s.c.stage == Collect && !s.host.view(0).war.threatened() &&
            s.c.pledged == n.quantity && stock == initial - n.quantity && !s.c.delivered,
        "double charge or instant credit");
  s.roundTrip();
  int envoys = 0;
  for (auto &r : s.t.adults) {
    if (r.post.duty != Duty::Expedition)
      continue;
    ++envoys;
    check(!s.host.request(1, {Verb::Possess, 0, r.id}).empty() &&
              !s.host.request(1, {Verb::Stop, 0, 0, {}, {r.id}}).empty() &&
              !s.host.request(1, {Verb::Target, 0, s.w.sides[0].base, {}, {r.id}}).empty(),
          "orders diverted an envoy before collection");
  }
  check(envoys == (n.quantity + WarCouncil::carryLimit - 1) / WarCouncil::carryLimit, "wrong envoy count");
  // The defending sentry must respect safe passage up to the store.
  int guard = s.w.spawn(Guard, 0, s.c.objective + Point{4, 1});
  auto intercept = [&] {
    for (auto &r : s.t.adults)
      if (r.post.duty == Duty::Expedition)
        s.w.objects[r.id].hp = 0;
  };
  if (failure && !afterPickup)
    intercept();
  else {
    s.waitFor(Return, 50);
    check(s.c.outcome == WarOutcome::Treaty && !s.c.pledged && s.c.carried == n.quantity &&
              !s.w.sides[1].stock[2] && !s.w.objects[guard].enemy,
          "collection bypassed route or safe passage");
    s.roundTrip();
    if (failure)
      intercept();
  }
  s.waitFor(Recover, 80);
  s.roundTrip();
  check(stock == initial - ((failure && !afterPickup) ? 0 : n.quantity) && !s.c.carried && !s.c.pledged,
        "seller refund crossed collection boundary");
  const bool refund = failure && !afterPickup;
  check(terms.handover == (refund ? Handover::Refunded : Handover::Collected) &&
            terms.quantity == n.quantity && defence.demand[warIndex(n.good)].available == stock &&
            terms.secondsLeft(terms.until - 1) == 1 && !terms.secondsLeft(terms.until),
        "defender receipt, current stock or truce expiry incorrect");
  check(s.c.delivered == (failure ? 0 : n.quantity) && s.c.delivered == s.w.sides[1].stock[2],
        "treaty cargo credited incorrectly");
  s.seconds(100);
  check(s.c.declarations == 1, "truce broken");
}

void guardedDepot(World &w) {
  layout(w);
  auto &u = w.objects[w.spawn(Guard, 0, {-40, 3})];
  while (!jobAllowed(Job::Watch, u.appearance))
    ++u.appearance;
}

void timberTerms(bool guarded) {
  Scene s(true, false, guarded ? guardedDepot : layout);
  auto &host = s.host;
  auto &town = host.view(0);
  auto &logs = s.w.sides[0].stock[1];
  auto wood = int(Resource::Wood);
  // Provision the defender's hearths before measuring the treaty reserve.
  // Recalling a shopper must not add an unrelated fuel bill halfway through.
  for (auto &family : const_cast<TownView &>(town).families)
    family.firewood = fuelCost(House);
  // Both councils want a tower. The defender lacks stone, the attacker timber.
  check(host.request(0, {Verb::Plan, int(Tower), 0, {-34, -10}}).empty(), "defender's project");
  s.w.sides[1].stock[1] = 0;
  s.w.sides[1].stock[2] = spec(Tower).cost[2];
  s.waitFor(Muster, 100);
  int worker = town.adults.front().id;
  check(host.request(0, {Verb::Stop, 0, 0, {}, {worker}}).empty(), "stop shopper");
  check(host.request(0, {Verb::Hold, 0, 0, {}, {worker}}).empty(), "keep post");
  auto n = town.war.incoming[1];
  check(n.good == Resource::Wood && n.quantity, "expected timber claim");
  s.w.config.slots[0].seat = Seat::Normal;
  int keep = town.war.demand[warIndex(n.good)].required;
  check(keep >= spec(Tower).cost[1] && keep + n.quantity < town.market.goal[n.good], "timber fixture");
  logs = keep + n.quantity - 1;
  s.seconds(4);
  check(s.c.declared() && logs == keep + n.quantity - 1, "gave away the tower's timber");
  ++logs;
  check(host.request(0, {Verb::Reserve, wood, 100}).empty(), "defender's reserve");
  s.seconds(1);
  check(s.c.declared(), "ignored custom reserve");
  check(host.request(0, {Verb::Reserve, wood, MarketBook{}.goal[n.good]}).empty(), "ordinary reserve");
  int stall = s.w.nearest(0, s.w.sides[0].capital, Market);
  check(host.request(0, {Verb::Sell, wood, 1, {}, {stall}}).empty(), "pending export");
  s.seconds(1);
  check(s.c.declared() && town.market.request.quantity, "double-promised timber");
  check(host.request(0, {Verb::Cancel, 0, 0, {}, {stall}}).empty(), "cancel export");
  if (!guarded) {
    // A contracted delivery can restore the full market reserve. Wait for
    // it until the job is cancelled, without spending the uncut timber.
    int tree = s.w.spawn(Tree, -1, {-42, 11});
    logs = town.market.goal[n.good] + n.quantity - 1;
    check(host.request(0, {Verb::Target, 0, tree, {}, {worker}}).empty(), "hire woodcutter");
    s.seconds(1);
    check(s.c.declared() && town.war.demand[warIndex(n.good)].arriving, "ignored timber on order");
    check(host.request(0, {Verb::Hold, 0, 0, {}, {worker}}).empty(), "cancel pending timber");
    logs = keep + n.quantity;
    auto &f = const_cast<TownView &>(town).families.front();
    f.grievance[warIndex(n.good)] = 5;
    s.seconds(1);
    check(s.c.declared() && town.war.demand[warIndex(n.good)].pressure, "ignored local objection");
  }
  s.seconds(1);
  if (guarded) {
    check(s.c.declared() && logs == keep + n.quantity, "secure watch spent its reserve");
    return;
  }
  check(s.c.stage == Collect && logs == keep && s.c.pledged == n.quantity && !s.c.delivered,
        "exposed watch failed to settle out of spare timber");
  s.waitFor(Recover, 100);
  check(s.c.outcome == WarOutcome::Treaty && s.c.delivered == n.quantity,
        "agreed timber did not travel home");
}

void protectMeals() {
  Scene s;
  emptyKitchen(s);
  s.waitFor(Muster, 110);
  auto &town = const_cast<TownView &>(s.host.view(0));
  auto n = town.war.incoming[1];
  check(n.good == Resource::Food && n.quantity, "expected food claim");
  // Settle any duty ration before measuring the two meals per person
  // that must remain in the treasury throughout this negotiation.
  const int worker = town.adults.front().id;
  check(s.host.request(0, {Verb::Stop, 0, 0, {}, {worker}}).empty(), "release duty ration");
  check(s.host.request(0, {Verb::Hold, 0, 0, {}, {worker}}).empty(), "hold during food terms");
  auto &f = town.families.front();
  f.pantry = 20;
  for (int i = 0; i < 2; ++i)
    f.children.emplace_back().born = s.w.tick;
  s.w.config.slots[0].seat = Seat::Normal;
  check(s.host.request(0, {Verb::Reserve, int(Resource::Food), 0}).empty(), "food reserve");
  auto &meals = s.w.sides[0].stock[0];
  meals = n.quantity + 5;
  s.seconds(4);
  check(s.c.declared() && meals == n.quantity + 5, "gave away a child's meal");
  ++meals;
  s.seconds(1);
  check(s.c.stage == Collect && meals == 6 && s.c.pledged == n.quantity, "ignored safe surplus");
}

void expiry() {
  Scene s;
  s.w.sides[0].stock[2] = 60;
  s.waitFor(Muster, 90);
  auto n = s.host.view(0).war.incoming[1];
  s.seconds(18);
  check(!n.secondsLeft(s.w.tick) && !settle(s, 0, 1, n.tick).empty() && s.w.sides[0].stock[2] == 60,
        "expired terms charged defender");
}

void depletion() {
  Scene s;
  s.w.sides[0].stock[2] = 0;
  s.waitFor(March, 90);
  s.waitFor(Recover, 80);
  check(s.c.outcome == WarOutcome::Empty && !s.c.delivered, "empty store produced goods");
  s.w.sides[0].stock[2] = 80;
  s.seconds(180);
  check(s.c.declarations == 1 && !s.c.declared(),
        "secret replenishment leaked, or empty store raided again");
  int market = s.w.nearest(0, s.w.sides[0].capital, Market);
  Command lot{Verb::Offer, int(Resource::Stone), 2, {}, {market}};
  lot.rate = 1;
  check(s.host.request(0, lot).empty(), "new supplies could not be listed");
  s.waitFor(Muster, 6);
  check(s.c.declarations == 2, "fresh listing ignored");
}
void reinforcements() {
  Scene s;
  s.waitFor(March, 90);
  for (int k = 0; k < 8; ++k)
    s.w.spawn(Guard, 0, s.c.objective + Point{-19.f, 2.f * k - 6.f});
  s.waitFor(Recover, 40);
  check(s.c.outcome == WarOutcome::Outnumbered && s.c.observed == 8 && !s.c.delivered,
        "ignored newly visible reinforcements");
  s.roundTrip();
}
void deterrence() {
  Scene guarded;
  std::vector<int> sentries;
  for (int n = 0; n < 6; ++n)
    sentries.push_back(guarded.w.spawn(Guard, 0, {-17.f, -6.f + 2.f * n}));
  guarded.waitFor(Petition, 100);
  guarded.seconds(5);
  check(guarded.c.observed == 6 && guarded.c.minimum == 5 && guarded.c.block == WarBlock::Troops &&
            !guarded.c.declarations,
        "ignored observed defenders or raided below minimum");
  guarded.roundTrip();
  for (int id : sentries)
    guarded.w.objects[id].hp = 0;
  guarded.waitFor(Muster, 5);
  check(!guarded.c.observed && guarded.c.minimum == WarCouncil::minimumForce,
        "visible garrison reduction did not lift deterrence");
  Scene concealed(true, true);
  for (int n = 0; n < 6; ++n)
    concealed.w.spawn(Guard, 0, {-17.f, -6.f + 2.f * n});
  concealed.waitFor(Scout, 100);
  check(concealed.c.observed == -1 && concealed.c.rival == -1, "read defenders behind fog");
  concealed.roundTrip();
}
void mandates() {
  Scene s(false);
  s.waitFor(Petition, 100);
  int held = s.t.adults[0].id, controlled = s.t.adults[1].id;
  check(s.host.request(1, {Verb::Hold, 0, 0, {}, {held}}).empty(), "hold under direct orders");
  check(s.host.request(1, {Verb::Possess, 0, controlled}).empty(), "enter first person");
  check(s.order(Approve, s.c.serial).empty(), "approve expedition");
  s.waitFor(Muster, 3);
  check(s.c.sent == 3 && s.w.objects[controlled].controlled() &&
            s.t.find(held)->post.duty != Duty::Expedition &&
            s.t.find(controlled)->post.duty != Duty::Expedition,
        "commandeered manually held or possessed resident");
  s.roundTrip();
  for (int loser : {0, 1}) {
    Scene ended;
    ended.waitFor(March, 100);
    check(ended.host.request(loser, {Verb::Surrender}).empty(), "surrender during campaign");
    check(ended.w.finished() && !ended.c.declared() && !ended.host.view(0).war.threatened(),
          "surrender left an outstanding declaration");
  }
}
void rout() {
  Scene s;
  s.waitFor(March, 100);
  int fallen = 0;
  for (const auto &r : s.t.adults)
    if (r.post.duty == Duty::Expedition && fallen < 2) {
      s.w.objects[r.id].hp = 0;
      ++fallen;
    }
  s.waitFor(Recover, 40);
  check(s.c.outcome == WarOutcome::Losses, "failed to break off after heavy losses");
  s.waitFor(Petition, 160);
  s.seconds(6);
  check(s.c.declarations == 1 && s.c.block == WarBlock::Troops && s.c.minimum > 4,
        "routed town sent the same depleted force again");
}
void withdraw() {
  Scene s;
  s.waitFor(March, 90);
  s.w.sides[1].stock[2] = 180;
  s.waitFor(Recover, 30);
  check(s.c.outcome == WarOutcome::Relieved && !s.c.delivered, "attacked after relief");
  Scene invaded;
  invaded.waitFor(March, 90);
  invaded.w.spawn(Guard, 0, {40, 5});
  invaded.waitFor(Recover, 40);
  check(invaded.c.outcome == WarOutcome::Alarm && !invaded.c.delivered, "abandoned home under attack");
}
} // namespace
int main() {
  abundance();
  famine();
  control();
  raid(false);
  raid(true);
  withdraw();
  deterrence();
  reinforcements();
  mandates();
  rout();
  treaty(false, false);
  treaty(true, false);
  treaty(true, true);
  timberTerms(false);
  timberTerms(true);
  protectMeals();
  expiry();
  depletion();
  std::puts("Campaigns: abundance, consultation, scouting, reserve, recall, embargo, cargo, interception, "
            "defence, deterrence, control, surrender, terms, depletion and regrouping passed.");
}
