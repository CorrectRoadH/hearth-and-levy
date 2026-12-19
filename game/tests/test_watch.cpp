#include "town_fixture.hpp"
using namespace town_test;
namespace {
Command goal(WatchRule rule, int amount) {
  return {Verb::WatchPlan, int(rule), amount};
}
struct Post : Game {
  int depot = spawn(Depot, {4, 10});
  int farm = spawn(Farm, {-5, -11});
  int barracks = spawn(Barracks, {-10, -6});
  int range = spawn(Range, {9, -11});
  Post() {
    spawn(Forge, {0, -9});
    // All four residents are initially held. Hire a smith, forge a kit
    // and then release the smith to choose the next shift.
    side.ore = 4;
    set(Job::Smith);
    until([&] { return t.armour == 1; });
    check(!side.ore && side.stock[1] == 108, "unfunded equipment");
  }
  void enlist(bool bow) {
    int people = side.population;
    send(goal(bow ? WatchRule::Archers : WatchRule::Guards, 1));
    send({Verb::Release, 0, 0, {}, {id}});
    until([&] { return r().agreement.kit; });
    auto report = t.watchReport(w, 0);
    check(!t.armour && report.vacancies() == 0 && !report.soldiers(), "counted recruits twice");
    until([&] { return u.kind == (bow ? Bowman : Guard); });
    until([&] { return r().post.duty == Duty::Patrol; });
    check(side.population == people && r().choice == Job::Auto && u.order.task == Task::Patrol,
          "not a volunteer");
    check(side.stock[1] == (bow ? 102 : 108), "bow materials");
    check(t.watchReport(w, 0).soldiers() == 1, "watch count");
  }
};
void sentries() {
  Post g;
  check(!g.host.request(1, goal(WatchRule::Protect, g.depot)).empty(), "directed another town's patrols");
  check(!g.host.request(0, goal(WatchRule::Protect, g.id)).empty(), "patrol selected a resident");
  check(!g.host.request(0, goal(WatchRule::Count, 0)).empty(), "accepted invalid policy");
  g.send(goal(WatchRule::Guards, 5));
  check(g.t.market.wanted[Resource::Kit] >= 4 && g.t.market.wanted[Resource::Ore] >= 16,
        "kit shortage did not reach smiths");
  check(!g.host.request(0, goal(WatchRule::Archers, g.w.config.limit)).empty(), "oversubscribed roster");
  g.enlist(false);
  check(g.r().post.site == g.depot, "mine not protected");
  g.send(goal(WatchRule::Protect, g.farm));
  g.until([&] { return g.r().post.site == g.farm; });
  Point post = g.w.objects[g.farm].p;
  g.until([&] { return distance(g.u.p, post) < 6; });
  auto at = g.u.p;
  g.step(tickRate);
  check(distance(at, g.u.p) > .5f, "stationary patrol");
  auto &farm = g.w.objects[g.farm];
  farm.hp = 0;
  g.step(5);
  check(!g.t.watch.focus && g.r().post.site != g.farm, "lost post retained");
  auto id = g.w.spawn(Guard, 1, g.side.capital + Point{28, 0});
  auto &foe = g.w.objects[id];
  // An unseen unit is nearby, but cannot be followed through fog.
  while ((g.w.tick + 1) % 20 != 5)
    g.step();
  g.w.sight[0].tiles.fill(0);
  g.step();
  check(!g.t.watch.hostiles && g.r().post.duty != Duty::Respond, "watched through fog");
  g.send({Verb::Hold, 0, 0, {}, {g.id}});
  foe.p = foe.prev = foe.anchor = g.side.capital + Point{12, 0};
  g.step(5);
  check(g.t.watch.hostiles == 1 && g.r().post.duty == Duty::Field && g.u.order.task == Task::Guard,
        "interrupted hold");
  g.stop();
  g.until([&] { return g.r().post.duty == Duty::Respond; });
  auto contact = g.t.watch.lastSeen;
  foe.p = foe.prev = foe.anchor = {35, -15};
  g.step(6);
  check(g.t.watch.hostiles == 0 && g.t.watch.lastSeen == contact && g.u.order.task != Task::Attack,
        "tracked hidden raider");
  g.until([&] { return g.r().post.duty == Duty::Patrol; });
  auto packet = snapshot(g.w, g.t, 0);
  World guest(config(), [](World &w) { w.managed = true; });
  TownView ledger;
  wire::Reader read(packet.data);
  receiveView(read, guest, ledger, 0);
  check(ledger.watch == g.t.watch && ledger.find(g.id)->post == g.r().post &&
            ledger.find(g.id)->nextPay == g.r().nextPay,
        "watch replication");
}
void payroll() {
  Post g;
  g.enlist(true);
  g.send({Verb::Pledge, int(Job::Archer), 2});
  check(g.t.watchReport(g.w, 0).payroll == 4, "advertised wage");
  int before = g.r().earned;
  g.until([&] { return g.r().earned != before; }, 34);
  check(g.r().earned == before + 4, "missed or duplicated salary");
  g.send({Verb::Charter, int(Charter::Wages)});
  int funds = g.side.stock[3];
  g.side.stock[3] = 0;
  g.purse -= funds;
  g.until([&] { return g.r().unpaidSince != 0; }, 35);
  check(g.t.watchReport(g.w, 0).overdue == 1 && g.r().earned == before + 4, "invented back pay");
  g.send({Verb::Charter, int(Charter::Reciprocal)});
  g.until([&] { return !g.r().unpaidSince; }, 6);
  check(g.logged(Entry::Rations), "shared duty did not supply the household");
  g.send({Verb::Release, 0, 0, {}, {g.id}});
  check(!g.r().nextPay && g.u.kind == Worker && g.t.armour == 1 && g.r().post.duty == Duty::None,
        "stand down failed");
}
void neighbours() {
  Post g;
  g.enlist(true);
  check(g.u.order.sentry, "missing town patrol status");
  auto site = g.u.p + Point{5.f, 2.f};
  auto civilian = g.w.spawn(Worker, 1, site);
  auto post = g.w.spawn(Guard, 1, site + Point{1.f, 1.f});
  auto &sentry = g.w.objects[post];
  sentry.order = {Task::Patrol, 0, site};
  sentry.order.sentry = true;
  sentry.anchor = site + Point{1.f, 0};
  int health = g.w.objects[civilian].hp;
  for (int i = 0; i < tickRate * 4; ++i) {
    g.step();
    check(!g.u.enemy && !sentry.enemy && !g.t.watch.hostiles && g.w.objects[civilian].hp == health,
          "routine patrol provoked border combat");
  }
  // A player's explicit military order still changes the encounter.
  g.send({Verb::Target, 0, post, {}, {g.id}});
  g.until([&] { return g.w.objects[post].hp < g.w.objects[post].maxHp; }, 12);
  check(!g.u.order.sentry && g.u.order.task == Task::Attack, "target order lost to border patrol");
}
void escape(bool own) {
  Game g;
  if (own)
    g.personal(Job::Timber);
  else
    g.set(Job::Timber);
  g.until([&] { return g.u.load >= 2; });
  auto pact = g.r().agreement.pact;
  int invader = g.w.spawn(Guard, 1, g.u.p + Point{4, 1});
  g.until([&] { return g.r().post.duty == Duty::Shelter; }, 3);
  int carried = g.u.load;
  check(carried >= 2 && g.r().agreement.pact == pact && g.r().agreement.stage == Delivery::Returning,
        "lost cargo in flight");
  g.until([&] { return g.u.inside != 0; }, 6);
  if (g.w.valid(invader))
    g.w.objects[invader].hp = 0;
  g.until([&] { return !g.r().agreement.active() && !g.u.load; });
  check(g.r().possessions[Resource::Wood] == (own ? carried : 0), "worker lost their gathering rights");
  check(g.side.collected[1] == (own ? 0 : carried), "shelter credited the wrong store");
}
} // namespace
int main() {
  sentries();
  payroll();
  neighbours();
  escape(false);
  escape(true);
  std::puts("Watch passed. Patrols, orders, fog, wages, rations and cargo ownership.");
}
