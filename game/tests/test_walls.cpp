#include "town_fixture.hpp"
#include "town/layout.hpp"
#include <limits>
using namespace town_test;
namespace {
Command wall(Point a, Point b, bool queue = false) {
  Command c{Verb::WallLine, int(queue), 0, a};
  c.end = b;
  return c;
}
Command stockade(Point a, Point b, bool queue = false) {
  auto c = wall(a, b, queue);
  c.target = int(Palisade);
  return c;
}
void plans() {
  Game g;
  auto a = g.side.capital + Point{-4, -11};
  auto b = a + Point{9.2f, 0};
  auto cost = g.side.stock[2];
  int grown = g.w.count(0, Wall, false);
  auto invalid = [&](Command c) {
    check(!g.host.request(0, c).empty(), "should have refused wall");
    check(g.w.count(0, Wall, false) == grown && g.side.stock[2] == cost && g.t.plans.empty(),
          "partial placement");
  };
  invalid(wall(a, b)); // full price exceeds stores
  invalid(wall(a, g.side.capital, true));
  invalid(wall(a, {71, -11}, true));
  invalid(wall(a, {a.x, std::numeric_limits<float>::quiet_NaN()}, true));
  invalid(wall({30, 0}, {34, 0}, true));
  auto cmd = wall(a, b, true);
  wire::Writer order(wire::Message::Order);
  order.command(cmd);
  wire::Reader read(order.data);
  auto copy = read.command();
  read.finish();
  check(copy.p == a && copy.end == b && copy.value == 1, "wall order lost endpoints");
  g.send(copy);
  check(g.t.plans.size() == 1 && g.t.plans.front().sections == 6 && g.t.plans.front().stone() == 72,
        "wall queue count");
  check(g.t.market.wanted[Resource::Stone] == 72 - cost && g.side.stock[2] == cost, "planned stone demand");
  auto p = snapshot(g.w, g.t, 0);
  World guest(config(), [](World &w) { w.managed = true; });
  TownView town;
  wire::Reader view(p.data);
  receiveView(view, guest, town, 0);
  check(town.plans == g.t.plans, "wall plan replication");
  check(!g.host.request(0, {Verb::Plan, int(House), 0, b}).empty(), "reserved last section twice");
  check(!g.host.request(1, copy).empty(), "built in foreign fog");
  g.step(tickRate);
  check(g.w.count(0, Wall, false) == 1 && !g.w.count(0, Wall) && g.side.stock[2] == cost - 12 &&
            g.t.plans[0].sections == 5,
        "incremental foundation");
  g.send({Verb::CancelPlan, 0});
  check(g.t.plans.empty() && g.side.stock[2] == cost - 12, "cancellation refunded used stone");
}
void construction() {
  Game g;
  auto a = g.side.capital + Point{-4, -11};
  auto b = a + Point{3.68f, 0};
  auto centre = a + Point{1.84f, 0};
  auto along = Point{0, 3};
  int first = int(g.w.objects.size());
  g.send(wall(a, b));
  check(g.w.count(0, Wall, false) == 3 && g.side.stock[2] == 9, "stone cost");
  g.w.rebuild();
  check(g.w.nav.straight(centre + along, centre - along), "foundation trapped units immediately");
  auto next = g.t.wallLine(g.w, 0, b, b + Point{0, -3.68f});
  check(next.sections == 2 && distance(next.site, b) > 1.8f, "extension charged anchor");
  g.set(Job::Build);
  g.until([&] { return g.w.count(0, Wall) == 3; }, 48);
  g.step();
  check(!g.w.nav.straight(centre + along, centre - along), "walked through intact wall");
  Route route;
  check(g.w.nav.find(centre + along, centre - along, route) && route.corners.size() >= 2,
        "no path around short wall");
  auto &middle = g.w.objects[first + 1];
  middle.hp -= 39;
  int wood = g.side.stock[1];
  g.until([&] { return middle.hp == middle.maxHp; });
  check(g.side.stock[2] == 8 && g.side.stock[1] == wood, "wall repair used wrong materials");
  // Keep the worker out of the way before commissioning an angled wall.
  auto corner = g.side.capital + Point{-11, 9};
  g.side.stock[2] += 60;
  auto end = corner + Point{4, 4};
  int diagonal = int(g.w.objects.size());
  g.send(wall(corner, end));
  check(g.w.count(0, Wall, false) == 7 && std::abs(g.w.objects[diagonal].angle + battle::pi / 4.f) < .002f,
        "wrong wall heading");
}
void cover(Kind material) {
  Game g;
  Point a = g.side.capital + Point{11, -17}, b = a + Point{0, 10}, p = a + Point{0, 4};
  auto &wall = g.w.objects[g.w.spawn(material, 0, p)];
  auto &bow = g.w.objects[g.w.spawn(Bowman, 1, a)];
  auto &tower = g.w.objects[g.w.spawn(Tower, 1, a)];
  g.u.p = g.u.prev = g.u.anchor = b;
  int health = g.u.hp, stone = wall.hp;
  auto fire = [&](const Object &origin, bool high) {
    g.w.missiles.push_back({1, origin.id, g.id, g.w.tick, g.w.tick + 8, g.w.power(origin), a, b, high});
    g.step(8);
  };
  fire(bow, false);
  check(g.u.hp == health && wall.hp == stone - (material == Wall ? 1 : 3), "low arrow passed through wall");
  const int remaining = wall.hp;
  fire(tower, true);
  check(g.u.hp == health - g.w.power(tower) && wall.hp == remaining, "elevated shot did not clear the wall");
  // Destroy a real segment through the host's delayed damage path.
  auto &ram = g.w.objects[g.w.spawn(Ram, 1, p + Point{0, -2})];
  ram.order = {Task::Attack, wall.id, p};
  wall.hp = 10;
  g.w.sight[1].reveal(p, 12.f);
  g.until([&] { return !wall.alive(); }, 5);
  g.step();
  check(g.w.nav.clear(p), "breach stayed blocked");
}
void timber() {
  Game g;
  auto a = g.side.capital + Point{-4, -11};
  auto b = a + Point{9.2f, 0};
  auto stock = g.side.stock;
  const int bill = 6 * spec(Palisade).cost[1];
  check(!spec(Palisade).cost[2] && bill < 6 * spec(Wall).cost[2] &&
        spec(Palisade).seconds < spec(Wall).seconds && spec(Palisade).hp < spec(Wall).hp, "timber tradeoff");
  auto bad = stockade(a, b);
  bad.target += 256;
  check(!g.host.request(0, bad).empty(), "truncated material flag");
  bad.target = int(Gate);
  check(!g.host.request(0, bad).empty(), "forged gate line");
  g.side.stock[1] = bill - 1;
  check(!g.host.request(0, stockade(a, b)).empty() && !g.w.count(0, Palisade, false) &&
            g.side.stock[1] == bill - 1, "part-paid timber line");
  g.send({Verb::Reserve, int(Resource::Wood), 0});
  g.send(stockade(a, b, true));
  auto plan = g.t.plans.front();
  check(plan.kind == Palisade && plan.sections == 6 && plan.wood() == bill && !plan.stone() &&
            g.t.market.wanted[Resource::Wood] >= 19, "market ignored remaining timber");
  auto packet = snapshot(g.w, g.t, 0);
  World guest(config(), [](World &w) { w.managed = true; });
  TownView mirror;
  wire::Reader read(packet.data);
  receiveView(read, guest, mirror, 0);
  check(mirror.plans == g.t.plans, "timber plan replication");
  auto joint = g.t.wallLine(g.w, 0, b, b + Point{0, -3.68f});
  check(joint.sections == 2 && joint.kind == Wall, "stone extension rebought timber");
  g.step(tickRate);
  check(g.w.count(0, Palisade, false) == 1 && g.t.plans.front().sections == 5 &&
            g.side.stock[1] == bill - 1 - spec(Palisade).cost[1] && g.side.stock[2] == stock[2],
        "incremental wood purchase");
  g.send({Verb::CancelPlan, 0});
  g.set(Job::Build);
  g.until([&] { return g.w.count(0, Palisade) == 1; });
  auto &post = g.w.objects[g.w.nearest(0, a, Palisade)];
  post.hp -= repairYield(Palisade);
  const int left = g.side.stock[1];
  g.until([&] { return post.hp == post.maxHp; });
  check(g.side.stock[1] == left - 1 && g.side.stock[2] == stock[2], "timber repair took stone");
}

void gate() {
  Game g;
  Point centre = g.side.capital + Point{0, -12};
  Point side{Proposal::spacing, 0};
  Point forward{0, 3};
  auto wood = g.side.stock[1];
  g.send(stockade(centre - side * 3.5f, centre - side * 1.5f));
  auto p = centre + Point{.57f, .32f};
  auto snapped = g.t.gateSite(g.w, 0, p);
  check(distance(snapped.site, centre) < .01f, "gate missed the wall end");
  g.send({Verb::Plan, int(Gate), 0, p});
  check(g.t.plans.front() == snapped, "preview and reserved gate disagreed");
  auto extension = g.t.wallLine(g.w, 0, centre, centre + side * 3.5f, Palisade);
  check(extension.sections == 3 && distance(extension.site, centre + side * 1.5f) < .01f,
        "extension did not leave two bays for gate");
  auto reverse = g.t.wallLine(g.w, 0, centre + side * 3.5f, centre, Palisade);
  check(reverse.sections == extension.sections && distance(reverse.at(2), extension.site) < .01f,
        "line dragged toward gate did not meet its hinge");
  g.send({Verb::CancelPlan, 0});
  g.send({Verb::Project, int(Gate), 0, p});
  g.send(stockade(centre, centre + side * 3.5f));
  check(g.w.count(0, Palisade, false) == 6 && g.w.count(0, Gate, false) == 1 &&
            g.side.stock[1] == wood - 6 * spec(Palisade).cost[1] - spec(Gate).cost[1], "charged for gap");
  g.set(Job::Build);
  g.until([&] { return g.w.count(0, Gate) && g.w.count(0, Palisade) == 6; }, 70);
  g.send({Verb::Hold, 0, 0, {}, {g.id}});
  auto &door = g.w.objects[g.w.nearest(0, centre, Gate)];
  g.step();
  check(door.gateOpen() && g.w.nav.straight(centre + forward, centre - forward), "closed in peace");
  check(!door.blocksReach(centre + forward, centre - forward), "open gate blocked a shot");
  Point rear = centre - Point{std::sin(door.angle), std::cos(door.angle)};
  check(door.blocksReach(rear - side * 1.3f, rear + side * 1.3f), "folded leaf gave no cover");
  g.u.p = g.u.prev = g.u.anchor = centre;
  auto &enemy = g.w.objects[g.w.spawn(Guard, 1, centre - forward * 3.f)];
  enemy.order = {Task::Guard};
  g.step(tickRate);
  check(g.t.watch.alert(g.w.tick) && door.gateOpen(), "crushed occupant during alarm");
  g.u.p = g.u.prev = g.u.anchor = centre + forward;
  g.step(tickRate / 2);
  check(door.gate > 0 && door.gate < Object::gateTicks && door.gate - door.previousGate == 1,
        "gate did not swing progressively");
  check(!door.blocksReach(centre + forward, centre - forward), "half-open gap blocked a shot");
  World guest(config(), [](World &w) { w.managed = true; });
  TownView mirror;
  auto sync = [&] {
    auto packet = snapshot(g.w, g.t, 0);
    wire::Reader read(packet.data);
    receiveView(read, guest, mirror, 0);
  };
  sync();
  g.step();
  sync();
  auto &remote = guest.objects[door.id];
  check(remote.gate == door.gate && remote.previousGate == door.previousGate, "remote gate swing");
  g.step(tickRate);
  check(door.gate == Object::gateTicks && !g.w.nav.straight(centre + forward, centre - forward) &&
            door.blocksReach(centre + forward, centre - forward),
        "raider could cross barred gate");
  enemy.p = enemy.prev = enemy.anchor = g.w.sides[1].capital;
  g.until([&] { return door.gateOpen(); }, 16);
  check(g.w.nav.straight(centre + forward, centre - forward), "route stayed closed after withdrawal");
}

// A real two-town start. Endow one side so that the order of work is
// reproducible even when its first forager chooses a different resource.
// A closed pen stands between a worker and its far fence. The nearest free
// spot at that fence is inside, where nobody can go.
void pen() {
  Game g;
  constexpr float bay = Proposal::spacing;
  const Point middle = g.side.capital + Point{0, -16};
  int far = 0;
  for (int side = 0; side < 4; ++side)
    for (int place = -1; place < 2; ++place) {
      const float turn = float(side) * battle::pi / 2;
      const Point out{std::sin(turn), std::cos(turn)}, along{std::cos(turn), -std::sin(turn)};
      const int id = g.w.spawn(Palisade, 0, middle + out * (1.5f * bay) + along * (float(place) * bay));
      g.w.objects[id].angle = g.w.objects[id].lastAngle = -std::atan2(along.z, along.x);
      if (!place && out.z < -.5f)
        far = id;
    }
  g.w.rebuild();
  auto &fence = g.w.objects[far];
  g.u.p = g.u.prev = g.u.anchor = middle + Point{0, 7};
  fence.hp -= repairYield(Palisade);
  g.set(Job::Build);
  g.until([&] { return fence.hp == fence.maxHp; }, 40);
  Route route;
  check(g.w.nav.clear(middle) && !g.w.nav.find(g.u.p, middle, route), "the pen has a hole");
}
void outworks() {
  Settings s = config();
  s.map = Map::Frontier;
  s.seed = 913;
  World w(s, Community::found);
  Community host(w);
  auto &side = w.sides[0];
  side.stock = {850, 750, 400, 600};
  check(host.request(1, {Verb::Reserve, int(Resource::Wood), 500}).empty(), "set protected reserve");
  check(host.request(0, {Verb::Pledge, int(Job::Build), 3}).empty(), "offer a construction bonus");
  for (int i = 0; i < 60 * tickRate && !w.count(0, Gate, false); ++i)
    host.step();
  const int bays = w.count(0, Palisade, false);
  check(w.count(0, Gate, false) == 1 && bays >= 6 && !(bays % 2), "missing balanced front");
  check(!w.count(1, Gate, false) && !w.count(1, Palisade, false), "raided a protected timber reserve");
  District town(side.capital);
  auto gateId = *std::ranges::find_if(w.structures, [&](int id) {
    auto &b = w.objects[id];
    return !b.owner && b.alive() && b.kind == Gate;
  });
  auto &gate = w.objects[gateId];
  auto centre = town.local(gate.p);
  check(centre.x > 12 && std::abs(centre.z) < 1, "gate missed the approach");
  for (float flank : {-1.f, 1.f})
    for (int i = 0; i < bays / 2; ++i) {
      auto p = gate.p + town.side * ((1.5f + i) * Proposal::spacing * flank);
      check(std::ranges::any_of(w.structures, [&](int id) {
        auto &b = w.objects[id];
        return !b.owner && b.alive() && b.kind == Palisade && distance(b.p, p) < .01f;
      }), "hole in a paid frontage");
    }
  // A later player housing plan takes the next foundations while paid
  // sections remain in place and can resume after the house is finished.
  int houses = w.count(0, House, false);
  bool planned = false;
  for (int x = -27; x <= 10 && !planned; x += 2)
    for (int z = -18; z <= 18 && !planned; z += 2)
      planned = host.request(0, {Verb::Plan, int(House), 0, town.at(float(x), float(z))}).empty();
  check(planned, "missing a clear home site");
  for (int i = 0; i < 3 * tickRate && !host.view(0).plans.empty(); ++i)
    host.step();
  check(w.count(0, House, false) == houses + 1 && !gate.complete() && w.count(0, Palisade, false) == bays,
        "the watch overruled a funded housing order");
  for (int i = 0; i < 6 * Community::day && (!w.count(0, Tower) || w.count(0, Palisade) <= bays); ++i)
    host.step();
  check(gate.complete() && w.count(0, Tower) && w.count(0, Palisade) > bays, "defences never grew past the road");
  auto &tower = w.objects[w.nearest(0, gate.p, Tower)];
  check(distance(gate.p, tower.p) < spec(Tower).reach && town.local(tower.p).x < centre.x,
        "tower cannot cover its own entrance");
}
} // namespace
int main() {
  plans();
  construction();
  cover(Wall);
  cover(Palisade);
  timber();
  gate();
  pen();
  outworks();
  std::puts("Walls passed. Stone, timber, repairs, gate traffic, alarms, combat and replication.");
}
