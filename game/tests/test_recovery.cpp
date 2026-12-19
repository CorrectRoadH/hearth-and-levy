#include "town_fixture.hpp"
using namespace town_test;

namespace {
using Resource::Food;
using Resource::Wheat;

void emptyStores(Game &g) {
  g.side.stock = {0, 0, 0, 0};
  g.purse = coins(g.w, g.host);
}
void privateContract(Game &g) {
  check(g.r().agreement.share && g.r().agreement.pact == Pact::Service, "no share in production");
  check(!g.t.heldMeals && !g.t.heldCoins, "empty pantry entered escrow");
  World mirror(config(), [](World &empty) { empty.managed = true; });
  auto message = snapshot(g.w, g.t, 0);
  wire::Reader reader(message.data);
  TownView ledger;
  receiveView(reader, mirror, ledger, 0);
  check(ledger.find(g.id)->agreement == g.r().agreement, "lost payment terms");
}
void field() {
  Game g;
  emptyStores(g);
  int bush = g.w.nearest(-1, g.side.capital, Berries);
  int before = g.w.objects[bush].amount;
  Command harvest{Verb::Target, 0, bush, {}, {g.id}};
  g.send(harvest);
  privateContract(g);
  g.stop();
  check(!g.r().possessions[Food] && !g.side.stock[0], "paid for cancelled harvest");
  g.send(harvest);
  g.until([&] { return !g.r().agreement.active(); });
  int yield = before - g.w.objects[bush].amount;
  check(yield > 1 && g.r().possessions[Food] == 1 && g.side.stock[0] == yield - 1 &&
            g.side.collected[0] == yield - 1,
        "harvest share was not deducted");
  check(!g.side.stock[3] && g.r().services == 1, "cash invented or no service recorded");

  Game paid;
  emptyStores(paid);
  paid.send({Verb::Charter, int(Charter::Wages)});
  check(!paid.host.request(0, harvest).empty(), "paid charter bypassed by emergency harvest");
}
void kitchen() {
  Game g;
  emptyStores(g);
  auto &grain = const_cast<TownView &>(g.t).granary;
  grain[Wheat] = 12;
  int meals = g.family().pantry;
  g.set(Job::Cook);
  g.until([&] { return g.r().agreement.active(); });
  privateContract(g);
  check(grain[Wheat] == 6, "no fuel-free recipe");
  g.stop();
  check(grain[Wheat] == 12 && g.family().pantry == meals && !g.side.stock[0], "cancelled batch paid out");
  g.set(Job::Cook);
  g.until([&] { return g.t.mealsCooked > 0; });
  check(g.t.mealsCooked == cropInfo(Wheat).meals && g.side.stock[0] == g.t.mealsCooked - 1 &&
            g.family().pantry == meals + 1 && g.r().services == 1,
        "kitchen share wrong");
  check(grain[Wheat] == 6 && !g.t.heldMeals, "grain or escrow miscounted");
}
enum class Land { Open, Crowded, Ordered };

Point fieldSite(const Game &g) {
  for (int id : g.w.structures) {
    const auto &b = g.w.objects[id];
    if (b.owner == 0 && b.kind == Farm && b.alive())
      return b.p;
  }
  check(false, "automatic farming stopped");
  return {};
}

void fieldAndWoodlot(Land land) {
  // Use the real planner to find the first choice on this map.
  Game control;
  control.w.config.map = Map::Frontier;
  control.spawn(Market, {0, -9});
  control.step(4 * tickRate);
  Point first = fieldSite(control);

  Game g;
  g.w.config.map = Map::Frontier;
  g.spawn(Market, {0, -9});
  g.side.stock[1] = 0;
  int stand = g.w.spawn(Tree, -1, first);
  auto &tree = g.w.objects[stand];
  tree.amount = 1;
  Point start = g.u.p;
  g.send({Verb::Target, 0, stand, {}, {g.id}});
  g.until([&] { return !g.w.valid(stand) && !g.u.load; });
  g.send({Verb::Hold, 0, 0, {}, {g.id}});
  g.u.p = g.u.prev = start;
  if (land == Land::Crowded) {
    // A dense wood leaves one clearing over the cut stump.
    for (int x = -14; x <= 14; ++x)
      for (int z = -14; z <= 14; ++z) {
        Point p = g.side.capital + Point{x * 2.5f, z * 2.5f};
        if (distance(p, first) < 5.2f)
          continue;
        bool clear = std::ranges::none_of(g.w.objects, [&](const auto &o) {
          return o.active() && distance(p, o.p) < spec(Tree).radius + o.radius();
        });
        if (clear)
          g.w.spawn(Tree, -1, p);
      }
  }
  g.w.rebuild();
  check(g.w.canPlace(0, Farm, first, true), "original field site blocked");
  if (land == Land::Ordered)
    g.send({Verb::Plan, int(Farm), 0, first});
  g.side.stock[1] = spec(Farm).cost[1];
  g.step(4 * tickRate);
  auto where = fieldSite(g);
  bool covers = distance(where, first) < tree.radius() + spec(Farm).radius + .36f;
  check(covers == (land != Land::Open) && !g.side.stock[1] && g.w.count(0, Farm, false) == 1,
        "field ignored a viable woodlot, explicit order or last feasible plot");
  if (land == Land::Ordered)
    check(where == first, "moved the player's farm");
}

void woodlot(Map map, bool foundation) {
  Game g;
  g.w.config.map = map;
  int id = g.w.nearest(-1, g.side.capital, Tree);
  auto &tree = g.w.objects[id];
  tree.amount = 1;
  g.send({Verb::Target, 0, id, {}, {g.id}});
  g.until([&] { return !g.w.valid(id) && !g.u.load; });
  int felled = tree.killed;
  check(felled >= 0 && g.side.stock[1] == 111, "wrong tree or no delivery");
  if (foundation)
    g.send({Verb::Project, int(House), 0, tree.p});
  int start = g.side.stock[1];
  // Prevent new jobs during the fallow period. The military and market
  // systems remain live, and all scheduling uses the same host clock.
  for (int second = 0; second < 600; second++) {
    if (second % 20 == 0)
      for (int owner = 0; owner < 2; owner++) {
        Command hold{Verb::Hold};
        for (auto &r : g.host.view(owner).adults)
          hold.ids.push_back(r.id);
        check(g.host.request(owner, hold).empty(), "hold resident");
      }
    g.step(tickRate);
    auto hour=Community::hour(g.w.tick);
    if (g.w.valid(id)&&hour>=6&&hour<=15)
      break;
  }
  bool renewed = map == Map::Frontier && !foundation;
  check(g.w.valid(id) == renewed, "woodlot ignored foundation or finite deposit rule");
  if (!renewed)
    return;
  check(g.w.tick - felled >= 3 * Community::day && tree.amount == 24 && g.side.stock[1] == start,
        "regrowth credited timber without work");
  check(std::ranges::count(g.w.sources, id) == 1 && std::ranges::is_sorted(g.w.sources),
        "duplicate resource node");
  g.send({Verb::Target, 0, id, {}, {g.id}});
  g.until([&] { return g.side.stock[1] > start; });
  check(g.side.stock[1] + tree.amount == start + 24, "renewed stand duplicated timber");
}
} // namespace
int main() {
  field();
  kitchen();
  fieldAndWoodlot(Land::Open);
  fieldAndWoodlot(Land::Crowded);
  fieldAndWoodlot(Land::Ordered);
  woodlot(Map::Plains, false);
  woodlot(Map::Frontier, true);
  woodlot(Map::Frontier, false);
  std::puts("Harvest and kitchen shares, cancelled work, finite groves and Frontier regrowth passed.");
}
