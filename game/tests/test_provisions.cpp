#include "town_fixture.hpp"
using namespace town_test;
namespace {
using enum Resource;
Command preference(const Family &family, HouseRule field, int value) {
  Command c{Verb::Household, int(field), value, {}, {family.house}};
  c.serial = family.id;
  return c;
}
void mirror(Game &g) {
  World copy(config(), [](World &blank) { blank.managed = true; });
  TownView view;
  auto packet = snapshot(g.w, g.t, 0);
  wire::Reader reader(packet.data);
  receiveView(reader, copy, view, 0);
  check(view.families == g.t.families && view.adults == g.t.adults, "private provisioning state");
  check(copy.objects[g.id].load == g.u.load, "shopping cargo absent");
}
void plans() {
  Game g;
  g.spawn(Market, {0, -9});
  g.step(tickRate);
  auto &home = g.family();
  auto command = preference(home, HouseRule::Meals, 4);
  wire::Writer packet(wire::Message::Order);
  packet.command(command);
  wire::Reader reader(packet.data);
  auto copy = reader.command();
  reader.finish();
  check(copy.serial == home.id && copy.ids == command.ids, "missing household identity in command");
  g.send(copy);
  g.send(preference(home, HouseRule::Fuel, 3));
  g.send(preference(home, HouseRule::Savings, 12));
  g.send(preference(home, HouseRule::Trade, int(Shopping::BuyOnly)));
  auto supplies = g.t.provisions(g.w)[g.r().family];
  check(supplies.meals.goal == 8 && supplies.fuel.goal == 3 && home.policy.savings == 12, "house rules");
  auto before = home;
  auto wrong = copy;
  wrong.ids.front() = g.t.families.back().house;
  for (auto c : {wrong, preference(home, HouseRule::Savings, 21), preference(home, HouseRule::Trade, 256),
                 preference(home, HouseRule::Fuel, 4), preference(home, HouseRule::Meals, 0)}) {
    check(!g.host.request(0, c).empty() && home == before, "invalid household preference accepted");
  }
  check(!g.host.request(1, command).empty(), "foreign household policy accepted");
  mirror(g);
}
void groceries() {
  Game g;
  g.keepBystanders = true;
  int shop = g.spawn(Market, {0, -9});
  g.step(tickRate);
  int food = g.side.stock[0], gold = g.side.stock[3], purse = g.family().coins;
  int stored = g.family().pantry;
  g.send(preference(g.family(), HouseRule::Meals, 4));
  g.send(preference(g.family(), HouseRule::Fuel, 0));
  auto sendShopper = [&] {
    g.send({Verb::Release, 0, 0, {}, {g.id}});
    g.until([&] { return g.r().visit.action == Allocation::Restock; });
  };
  sendShopper();
  auto first = g.r().visit;
  check(first.automatic && first.payment && first.quantity == 3 && first.destination == shop,
        "incorrect shopping list");
  check(g.side.stock[0] == food - 3 && g.family().coins == purse - first.payment && g.side.stock[3] == gold,
        "purchase not reserved");
  check(!g.u.load && g.family().pantry == stored, "purchase delivered remotely");
  auto held = g.t.provisions(g.w)[g.r().family];
  check(held.meals.incoming == 3 && !held.meals.need() && held.held == first.payment,
        "incomplete reservation");
  mirror(g);
  g.until([&] { return g.u.inside == shop; });
  check(!g.u.load, "shopper did not wait to collect");
  g.until([&] { return g.r().visit.returning; });
  check(g.u.load == 3 && g.u.cargo == Food && g.r().visit.atHome() && g.family().pantry == stored,
        "wrong cargo");
  mirror(g);
  g.stop();
  g.stop();
  check(!g.u.load && g.family().coins == purse && g.side.stock[0] == food && g.side.stock[3] == gold,
        "recall did not unwind exactly once");
  sendShopper();
  int paid = g.r().visit.payment;
  g.until([&] { return g.u.inside == g.family().house; });
  // The return from the second shopping trip can now cross lunch.
  // Only the two diners can have debited the original pantry.
  auto pantryBeforeDelivery = [&] { return stored - 2 * (g.w.tick / (Community::day / 4)); };
  check(g.family().pantry == pantryBeforeDelivery() && g.side.stock[3] == gold, "settled on the doorstep");
  g.until([&] { return !g.r().visit.active(); });
  // The next shift may reserve a civic ration on the same host tick.
  check(g.family().pantry == pantryBeforeDelivery() + 3 && g.side.stock[3] == gold + paid &&
            g.family().coins == purse - paid && g.side.stock[0] + g.t.heldMeals == food - 3 && !g.u.load,
        "incorrect household settlement");
  mirror(g);
}
void census(uint32_t seed, int days, bool verbose) {
  auto s = config();
  s.seed = seed;
  World w(s, Community::found);
  Community sim(w);
  auto &t = sim.view(0);
  auto &side = w.sides[0];
  int initial = coins(w, sim), well = 0, meals = 0, rest = 0, elapsed = 0;
  for (int n = 0; n < days * Community::day && !w.finished(); n++) {
    sim.step();
    if (w.tick % tickRate)
      continue;
    if (coins(w, sim) != initial) {
      std::printf("Treasury at %d: expected %d, found %d\n", w.tick, initial, coins(w, sim));
      check(false, "missing coins");
    }
    if (w.tick % (Community::day / 4) == 0) {
      for (auto &f : t.families) {
        well += !f.hunger;
        ++meals;
      }
    }
    if (Community::hour(w.tick) == 3)
      for (auto &r : t.adults) {
        if (military(w.objects[r.id].kind) || !t.families[r.family].house)
          continue;
        ++elapsed;
        if (w.objects[r.id].inside == t.families[r.family].house)
          ++rest;
      }
    if (w.tick % Community::day)
      continue;
    World copy(s, [](World &empty) { empty.managed = true; });
    TownView view;
    auto packet = snapshot(w, t, 0);
    wire::Reader reader(packet.data);
    receiveView(reader, copy, view, 0);
    check(view.adults == t.adults && view.families == t.families,
          "private accounts diverged during growth");
    int residents = 0, poor = 0, hungry = 0, stock = 0;
    for (auto &f : t.families) {
      residents += int(f.children.size());
      poor += f.coins < 4;
      hungry += f.hunger > 0;
      stock += f.pantry;
    }
    if(verbose){
      std::printf("Harvest d%d fields %d planted %d reaped %d wheat %d barley %d peas %d timber %d\n",
        w.tick/Community::day,w.count(0,Farm),t.sowings,t.harvests,t.granary[Resource::Wheat],
        t.granary[Resource::Barley],t.granary[Resource::Peas],side.stock[1]);
    }
    if (verbose || n + 1 == days * Community::day)
      std::printf("seed=%u d%2d people=%zu+%d homes=%zu/%zu fields=%d cooked=%d stock=%d pantry=%d "
                  "money=%d hungry=%d poor=%d clothing=%d well=%d%% rest=%d%%\n",
                  seed, w.tick / Community::day, t.adults.size(), residents, t.homes.size(),
                  t.families.size(), w.count(0, Farm), t.mealsCooked, side.stock[0], stock, side.stock[3],
                  hungry, poor, t.textiles.made, 100 * well / std::max(1, meals),
                  100 * rest / std::max(1, elapsed));
  }
  if (days == 24) {
    check(t.adults.size() > 25 && w.count(0, Farm) >= 3 && t.mealsCooked > 500,
          "households did not expand food production");
    check(well * 100 >= meals * 93 && rest * 100 >= elapsed * 93, "sustained hunger or missed sleep");
  }
}
} // namespace
int main(int argc, char **argv) {
  plans();
  groceries();
  census(argc > 2 ? uint32_t(std::atoi(argv[2])) : 913, argc > 1 ? std::clamp(std::atoi(argv[1]), 1, 80) : 24, argc > 1);
}
