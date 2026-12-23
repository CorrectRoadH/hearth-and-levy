#include "council_fixture.hpp"
#include "rts/session.hpp"

using namespace council_test;

namespace {
struct School : CouncilGame {
  School(){
    side.stock = {60, 300, 300, side.stock[3]};
  }
  void rich(){
    purse += 400;
    side.stock[3] += 400;
  }
  Command learn(Tech what, int stop = 0) const { return transmitted({Verb::Research, int(what), stop}); }
  bool refused(const Command& c) { return !host.request(0, c).empty(); }
  int workshop(Kind k, Point offset) {
    const int at = spawn(k, offset);
    check(w.objects[at].complete(), "workshop not ready");
    return at;
  }
};

World mirrored(const World& w, const TownView& t, int owner, TownView& copy) {
  auto message = snapshot(w, t, owner);
  World view(w.config, [](World& v) { v.managed = true; });
  wire::Reader packet(message.data);
  receiveView(packet, view, copy, owner);
  return view;
}

void rules() {
  School g;
  g.rich();
  auto crowd = g.learn(Tech::Town);
  crowd.ids = {g.id};
  check(g.refused(crowd) && g.refused({Verb::Research, techs}) && g.refused({Verb::Research, 0, 2}), "invalid order");
  check(g.refused(g.learn(Tech::Harvest)) && !g.side.pending, "crop rotation without a farm");
  const int farm = g.workshop(Farm, {-3, -11});
  const auto& keep = g.w.objects[g.side.base];
  check(g.refused(g.learn(Tech::Harvest, 1)), "gave up what was never begun");
  const auto before = g.side.stock;
  const auto spend = [&](Tech what) {
    g.send(g.learn(what));
    g.purse -= research(what).cost[3];
  };
  const auto stop = [&](Tech what, int share) {
    const auto held = g.side.stock;
    g.send(g.learn(what, 1));
    for (int i = 0; i < 4; ++i)
      check(g.side.stock[i] == held[i] + research(what).cost[i] / share, "wrong refund");
    g.purse += research(what).cost[3] / share;
  };

  // The whole price leaves the stores at once and buys one place in line.
  spend(Tech::Harvest);
  for (int i = 0; i < 4; ++i)
    check(g.side.stock[i] == before[i] - research(Tech::Harvest).cost[i], "wrong price");
  check(g.side.pending == 2 && g.w.objects[farm].queue.size() == 1 && g.logged(Entry::Materials), "not begun");
  check(g.refused(g.learn(Tech::Harvest)), "begun twice");
  spend(Tech::Saw);
  spend(Tech::Town);
  check(keep.queue.size() == 2, "second subject not in line");

  // Nothing of the second is used up while it waits.
  g.step(5 * tickRate);
  stop(Tech::Town, 1);
  check(g.side.pending == 6 && keep.queue.size() == 1, "gave up the wrong subject");
  g.until([&] { return g.side.has(Tech::Harvest) && g.side.has(Tech::Saw); }, research(Tech::Saw).seconds);
  check(!g.side.pending && keep.queue.empty() && g.w.objects[farm].queue.empty() && g.refused(g.learn(Tech::Harvest)),
        "not finished");
  check(std::ranges::any_of(g.w.news, [](const Event& e) { return e.player == 0 && e.text == "Crop rotation complete."; }),
        "no news of the end");

  // Second thoughts cost nothing. Half way through, half of it is gone.
  spend(Tech::Town);
  g.step(2);
  stop(Tech::Town, 1);
  spend(Tech::Town);
  g.step(research(Tech::Town).seconds * tickRate / 2);
  stop(Tech::Town, 2);
  g.step();

  // Later crafts wait for the charter, which every family welcomes.
  g.workshop(Forge, {11, 11});
  check(g.refused(g.learn(Tech::Blades)), "advanced craft without a charter");
  const int trust = g.t.families.front().civic.trust;
  spend(Tech::Town);
  g.until([&] { return g.side.has(Tech::Town); }, research(Tech::Town).seconds + 1);
  g.step(tickRate);
  check(g.t.families.front().civic.trust >= std::min(100, trust + 5), "the charter won no trust");

  // A lost workshop takes its lessons and their price with it.
  const int forge = g.w.nearest(0, g.side.capital, Forge);
  spend(Tech::Blades);
  check(g.side.pending == 1u << int(Tech::Blades), "smiths did not begin");
  check(g.w.objects[forge].queue.size() == 1, "not at the forge");
  const int raider = g.w.spawn(Guard, 1, g.w.objects[forge].p + Point{3.5f, 0});
  g.w.objects[raider].arms = {Resource::Sword};
  g.w.objects[forge].hp = 1;
  g.step(tickRate);
  const int purse = g.side.stock[3];
  check(g.w.apply(1, {Verb::Target, 0, forge, {}, {raider}}).empty(), "raider holds back");
  g.until([&] { return !g.w.valid(forge); });
  check(!g.side.pending && g.side.stock[3] == purse && !g.side.has(Tech::Blades) && g.refused(g.learn(Tech::Blades)),
        "lesson outlived its workshop");
  g.w.objects[raider].hp = 0;
  g.side.stock[3] = 0;
  g.purse -= purse;
  g.workshop(Forge, {11, 11});
  check(g.refused(g.learn(Tech::Blades)) && !g.side.pending, "learned without coins");
}

// The same crew brings home more with better tools.
int felled(bool saw) {
  Game g;
  if (saw)
    g.side.upgrades = 1u << int(Tech::Saw);
  g.set(Job::Timber);
  g.until([&] { return g.u.order.task == Task::Gather; });
  const int tree = g.r().workplace, before = g.w.objects[tree].amount;
  g.until([&] { return g.w.objects[tree].amount < before; });
  const int start = g.w.tick, from = g.w.objects[tree].amount;
  g.until([&] { return g.w.objects[tree].amount <= from - 5; }, 60);
  return g.w.tick - start;
}

void effects() {
  const int plain = felled(false), sawn = felled(true);
  check(sawn * 13 < plain * 10, "the frame saw saves no time");

  School g;
  g.rich();
  const int house = g.w.nearest(0, g.side.capital, House);
  auto& soldier = g.w.objects[g.w.spawn(Guard, 0, g.side.capital + Point{4, -9})];
  soldier.arms = {Resource::Sword, Resource::Mail};
  auto& archer = g.w.objects[g.w.spawn(Bowman, 0, g.side.capital + Point{6, -9})];
  archer.arms = {Resource::Bow};
  const int wall = g.w.armour(g.w.objects[house]), coat = g.w.armour(soldier), blow = g.w.power(soldier), shot = g.w.power(archer);
  const float reach = g.w.range(archer);
  g.side.upgrades = (1u << techs) - 1;
  check(g.w.armour(g.w.objects[house]) == wall + 4 && g.w.armour(soldier) == coat + 2 && g.w.power(soldier) == blow + 4 &&
            g.w.power(archer) == shot + 3 && g.w.range(archer) == reach + 2,
        "a craft has no effect");
  g.side.upgrades = 0;
  const int market = g.workshop(Market, {4, 12});
  const Command large{Verb::Sell, int(Resource::Wood), Realm::guildCart, {}, {market}};
  check(g.refused(large) && !g.t.market.request.quantity, "overloaded cart");
  g.side.upgrades = 1u << int(Tech::Caravan);
  g.send(large);
  check(g.t.market.request.quantity == Realm::guildCart, "the guild adds no room");
  g.mirror();
}

void views() {
  School g;
  g.rich();
  const int keep = g.side.base;
  g.send(g.learn(Tech::Town));
  g.send(g.learn(Tech::Saw));
  g.purse -= research(Tech::Town).cost[3] + research(Tech::Saw).cost[3];
  g.send({Verb::Rally, 1, 0, g.side.capital + Point{9, -4}});
  g.side.slain = 7;
  g.step(3 * tickRate);
  TownView copy;
  const auto own = mirrored(g.w, g.t, 0, copy);
  const auto& seen = own.sides[0];
  check(seen.pending == g.side.pending && seen.upgrades == g.side.upgrades && seen.slain == 7 && seen.rallied &&
            distance(seen.rally, g.side.rally) < .01f && own.objects[keep].queue.size() == 2 &&
            own.objects[keep].queue[0].remaining == g.w.objects[keep].queue[0].remaining,
        "own research lost on the way");
  TownView other;
  const auto rival = mirrored(g.w, g.host.view(1), 1, other);
  check(!rival.sides[0].pending && !rival.sides[0].rallied && !rival.sides[1].pending &&
            (!rival.valid(keep) || rival.objects[keep].queue.empty()),
        "a rival can read our plans");
}

void flag() {
  School g;
  const Point place = g.side.capital + Point{14, -13};
  check(g.w.nav.clear(place), "test ground is taken");
  check(g.refused({Verb::Rally, 1, 0, g.side.capital}) && g.refused({Verb::Rally, 2, 0, place}) &&
            g.refused({Verb::Rally, 1, 0, place, {g.id}}) && !g.side.rallied,
        "flag inside a building");
  const auto old = g.w.digest();
  g.send({Verb::Rally, 1, 0, place});
  check(g.side.rallied && g.w.digest() != old, "flag not raised");
  const auto close = [&](int id) { return distance(g.w.objects[id].p, place) < 6.f; };

  // A raised militia comes to the flag, and so does a club once it is cut.
  const int second = g.t.adults[1].id;
  g.send({Verb::FieldOrder, int(FieldOrder::Muster), 0, {}, {g.id}});
  g.until([&] { return close(g.id); }, 40);
  g.send({Verb::FieldOrder, int(FieldOrder::Arm), int(FieldRole::Club), {}, {second}});
  g.until([&] { return g.w.objects[second].stick() && close(second); }, 60);
  g.until([&] { return g.w.objects[second].order.task != Task::Move; }, 20);
  check(close(second), "left the flag again");
  g.send({Verb::Rally});
  check(!g.side.rallied, "flag not taken down");
  g.send({Verb::FieldOrder, int(FieldOrder::Move), 0, g.side.capital + Point{5, 1}, {g.id}});
  g.until([&] { return !close(g.id); }, 30);
  g.send({Verb::FieldOrder, int(FieldOrder::Muster), 0, {}, {g.id}});
  const Point here = g.u.p;
  g.step(8 * tickRate);
  check(distance(g.u.p, here) < 1.5f, "walked to a flag that is gone");
}

// A council that governs itself also moves with the times. The orders of a
// player survive a save.
void councils() {
  Settings s;
  s.slots[1].seat = Seat::Hard;
  auto w = std::make_unique<World>(s, Community::found);
  Community host(*w);
  int first = 0;
  for (int i = 0; i < 14 * Community::day && !first; ++i) {
    host.step();
    if (w->sides[1].pending)
      first = 1 + w->tick / Community::day;
  }
  check(first >= 4 && !w->sides[0].pending && !w->sides[0].upgrades, "the rival council never studies");

  Session game;
  check(game.start(), "cannot start");
  game.pause(false);
  const auto run = [](Session& s, int ticks) {
    for (const int end = s.world->tick + ticks; s.world->tick < end;)
      s.update(1. / tickRate);
  };
  const auto& home = game.world->sides[0];
  for (int i = 0; i < 200 && !game.world->objects[home.base].complete(); ++i)
    run(game, tickRate);
  check(game.world->objects[home.base].complete(), "the town centre was never built");
  Point place = home.capital;
  for (int i = 0; !game.world->nav.clear(place); ++i)
    place = home.capital + Point{std::sin(i * 2.4f), std::cos(i * 2.4f)} * (9.f + i * .2f);
  game.command({Verb::Research, int(Tech::Town)});
  game.command({Verb::Rally, 1, 0, place});
  run(game, 20 * tickRate);
  check(home.pending == 1, "the keep is not teaching");
  check(home.rallied, "no flag in the field");
  const auto file = std::filesystem::temp_directory_path() / "hearth-research-check.town";
  check(game.save(file), "cannot save");
  Session again;
  const bool same = again.load(file) && again.world->digest() == game.world->digest() && again.world->sides[0].pending == 1;
  std::error_code ignored;
  std::filesystem::remove(file, ignored);
  check(same, "research lost in a save");
}
} // namespace

int main() {
  check(price({0,0,40,1})=="40 stone and 1 coin"&&price({220,0,70,85})=="220 food, 70 stone and 85 coins"&&price({0,55,0,0})=="55 wood"&&
        several(1,"child","children")=="1 child"&&several(3,"child","children")=="3 children","the wording of prices");
  rules();
  effects();
  views();
  flag();
  councils();
  std::puts("Research, its effects and the rally flag work for players, councils, guests and saves.");
}
