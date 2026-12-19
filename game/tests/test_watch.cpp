#include "town_fixture.hpp"
#include "play/hand_prompt.hpp"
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
    // All four residents are initially held. Hire a smith, forge a sword
    // and then release the smith to choose the next shift.
    side.ore = 4;
    set(Job::Smith);
    until([&] { return t.armoury[Resource::Sword] == 1; });
    check(!side.ore && side.stock[1] == 108, "unfunded equipment");
  }
  void enlist(bool bow) {
    int people = side.population;
    send(goal(bow ? WatchRule::Archers : WatchRule::Guards, 1));
    send({Verb::Release, 0, 0, {}, {id}});
    until([&] { return r().agreement.training(); });
    auto report = t.watchReport(w, 0);
    check(!t.armoury[bow?Resource::Bow:Resource::Sword] && (!bow || t.armoury[Resource::Sword]==1) && report.vacancies() == 0 && !report.soldiers(), "counted recruits twice");
    until([&] { return u.kind == (bow ? Bowman : Guard); });
    until([&] { return r().post.duty == Duty::Patrol; });
    check(side.population == people && r().choice == Job::Auto && u.order.task == Task::Patrol,
          "not a volunteer");
    check(side.stock[1] == (bow ? 102 : 108), "bow materials");
    check(t.watchReport(w, 0).soldiers() == 1, "watch count");
  }
};
void trainingPriority() {
  // A lean pantry still leaves enough timber for a requested yard and
  // kitchen fuel, but the first field must precede any yard.
  for (bool planted : {false, true}) {
    Game g;
    g.spawn(Market, {0, 10});
    if (planted)
      g.spawn(Farm, {-5, -11});
    g.side.stock[0] = 1;
    g.side.stock[1] = spec(Range).cost[1] + 1;
    g.side.stock[2] = 0;
    g.send(goal(WatchRule::Guards, 1));
    g.send(goal(WatchRule::Archers, 1));
    g.step(4 * tickRate);
    check(g.w.count(0, Farm, false) == 1 && g.w.count(0, Range, false) == int(planted) &&
              !g.w.count(0, Depot, false) && g.side.stock[1] >= 1,
          "a missing stone shipment blocked the range or displaced a field");
  }
  // A sword cannot equip an archer. Reserve enough wood to make the
  // missing bow, then verify the forge and the range charge it only once.
  Post g;
  g.send({Verb::Hold, 0, 0, {}, {g.id}});
  g.send(goal(WatchRule::Archers, 1));
  const int logs = spec(Market).cost[1];
  g.side.stock[1] = logs;
  const auto duty = g.t.watchReport(g.w, 0);
  check(duty.bowReserve(1,0)==bowTimber && !duty.bowReserve(1,1),
        "reserved timber for a bow already in stock");
  g.step(4 * tickRate);
  check(!g.w.count(0, Market, false) && g.side.stock[1] == logs, "market spent a recruit's bow");
  g.send({Verb::Release, 0, 0, {}, {g.id}});
  g.until([&] { return g.r().agreement.training(); });
  check(g.side.stock[1]==logs-bowTimber && g.t.armoury[Resource::Sword]==1 &&
        g.r().agreement.good==Resource::Bow && !g.t.armoury[Resource::Bow],"missed or duplicate bow bill");
  g.side.stock[1] += bowTimber;
  g.until([&] { return g.w.count(0, Market, false) > 0; }, 5);
  check(!g.side.stock[1], "unfunded second recruit held up trade");

  Post ordered;
  ordered.send({Verb::Hold, 0, 0, {}, {ordered.id}});
  ordered.send(goal(WatchRule::Archers, 1));
  ordered.side.stock[1] = spec(House).cost[1];
  ordered.send({Verb::Plan, int(House), 0, ordered.side.capital + Point{-5, 12}});
  ordered.until([&] { return ordered.t.plans.empty(); }, 3);
  check(ordered.w.count(0, House, false) == 3 && !ordered.side.stock[1] && ordered.t.armoury[Resource::Sword] == 1,
        "automatic bow reservation overruled a paid player order");
}

void sentries() {
  Post g;
  check(!g.host.request(1, goal(WatchRule::Protect, g.depot)).empty(), "directed another town's patrols");
  check(!g.host.request(0, goal(WatchRule::Protect, g.id)).empty(), "patrol selected a resident");
  check(!g.host.request(0, goal(WatchRule::Count, 0)).empty(), "accepted invalid policy");
  g.send(goal(WatchRule::Guards, 5));
  check(g.t.market.wanted[Resource::Sword] >= 4 && g.t.market.wanted[Resource::Ore] >= 16,
        "sword shortage did not reach smiths");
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
  check(g.r().visit.action==Allocation::Discharge && g.r().equipped.loan(Resource::Bow) &&
        !g.t.armoury[Resource::Bow], "bow credited before return");
  g.until([&] { return !g.r().visit.active(); });
  check(!g.r().nextPay && g.u.kind == Worker && g.t.armoury[Resource::Bow] == 1 && g.t.armoury[Resource::Sword] == 1 && g.r().post.duty == Duty::None,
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
void intercept() {
  Post g;
  g.enlist(false);
  g.u.p = g.u.prev = g.side.capital + Point{5, -2};
  int archer = g.w.spawn(Bowman, 1, g.side.capital + Point{17, -2});
  g.w.rebuild();
  g.until([&] { return g.r().post.duty == Duty::Respond && g.u.enemy == archer; }, 2);
  // A swordsman intercepts the rescuer en route. Finish the existing
  // pursuit only after answering the immediate attack.
  int sword = g.w.spawn(Guard, 1, g.u.p + Point{0, -1.2f});
  g.w.objects[sword].order = {Task::Attack, g.id, g.u.p};
  g.w.rebuild();
  g.until([&] { return g.u.enemy == sword && g.u.swing >= 0; }, 2);
  check(g.r().post.duty == Duty::Respond, "lost the watch while defending against an interception");
}
void gateAlarm() {
  Game g;
  g.set(Job::Timber);
  g.until([&] { return g.u.load >= 2; });
  int stakes = g.spawn(Palisade, {19, 6});
  int bow = g.w.spawn(Bowman, 1, g.side.capital + Point{32, 6});
  g.w.rebuild();
  g.until([&] { return g.w.visible(1, g.w.objects[stakes]); }, 1);
  g.w.objects[bow].order = {Task::Attack, stakes, g.w.objects[stakes].p};
  check(distance(g.u.p, g.w.objects[bow].p) > g.w.range(g.w.objects[bow]) + 1.5f,
        "worker already within bowshot");
  g.until([&] { return g.r().post.duty == Duty::Shelter; }, 10);
  check(g.w.objects[stakes].hurt >= 0 && g.u.hurt < 0 && g.u.load >= 2,
        "worker did not take cover with their load when the palisade was hit");
  g.until([&] { return g.u.inside != 0; }, 6);
}
void militia(bool direct) {
  Game g;
  const int hall = g.side.base;
  g.spawn(Forge, {0, -9});
  g.side.ore = 4;
  g.set(Job::Smith);
  g.until([&] { return g.t.armoury[Resource::Sword] == 1; });
  g.send({Verb::Hold, 0, 0, {}, {g.id}});
  auto atHall = [&] { return handJob(g.w, g.t, g.r(), g.u, g.w.objects[hall], 0); };
  check(!g.t.emergencyDrill(g.w, 0) && atHall() == Job::Cook, "militia available in peacetime");
  if (direct) {
    g.u.p = g.u.prev = g.u.anchor = g.side.capital + Point{5.f, 0};
    g.u.angle = g.u.lastAngle = -battle::pi / 2;
    g.send({Verb::Possess, 0, g.id});
  }
  // An observed intruder beyond the keep's range. The trainee is still
  // a worker, the alarm is local, and the forge delivered the only kit.
  g.w.spawn(Guard, 1, g.side.capital + Point{18, 10});
  g.w.rebuild();
  g.until([&] { return g.t.emergencyDrill(g.w, 0); }, 2);
  check(atHall() == Job::Watch && !g.w.count(0, Guard), "no watch drill during an incursion");
  if (direct) {
    auto focus = focusAt(g.w, g.u, g.u.angle, 0);
    auto prompt = handPrompt(g.w, g.t, g.u, focus);
    check(focus.site == hall && prompt.caption.contains("militia"), "wrong first-person drill prompt");
  } else
    g.send({Verb::Release, 0, 0, {}, {g.id}});
  auto work = [&] {
    if (direct)
      g.send({Verb::Direct, drive::Use, g.id, {-battle::pi / 2, 0}});
    g.step();
  };
  for (int n = 0; n < 10 * tickRate && !g.r().agreement.training(); ++n)
    work();
  const auto drill = g.r().agreement;
  check(drill.training() && drill.publicWork() && g.r().workplace == hall && !g.t.armoury[Resource::Sword] &&
            !g.t.emergencyDrill(g.w, 0), "unfunded or duplicate militia shift");
  bool inside = false;
  for (int n = 0; n < 22 * tickRate && g.u.kind == Worker; ++n) {
    inside |= g.u.inside == hall;
    work();
  }
  check(g.u.kind == Guard && g.w.tick >= drill.begin + drill.quota - 1 && (direct || inside) &&
            g.logged(Entry::Equipped) && !g.t.emergencyDrill(g.w, 0) && g.side.population == 4,
        "militia skipped training, equipment or identity");
  const int due = g.r().nextPay, earned = g.r().earned;
  g.step(tickRate);
  check(g.r().nextPay == due + (direct ? 0 : Community::day / 4) &&
            g.r().earned == earned + (direct ? 0 : 2),
        "first response advance paid twice or before deployment");
}
} // namespace
int main() {
  trainingPriority();
  intercept();
  gateAlarm();
  militia(false);
  militia(true);
  sentries();
  payroll();
  neighbours();
  escape(false);
  escape(true);
  std::puts("Watch passed. Patrols, orders, fog, wages, rations and cargo ownership.");
}
