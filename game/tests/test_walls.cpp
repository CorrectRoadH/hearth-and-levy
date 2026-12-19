#include "town_fixture.hpp"
#include <limits>
using namespace town_test;
namespace {
Command wall(Point a, Point b, bool queue = false) {
  Command c{Verb::WallLine, int(queue), 0, a};
  c.end = b;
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
void cover() {
  Game g;
  Point a = g.side.capital + Point{11, -17}, b = a + Point{0, 10}, p = a + Point{0, 4};
  auto &wall = g.w.objects[g.w.spawn(Wall, 0, p)];
  auto &bow = g.w.objects[g.w.spawn(Bowman, 1, a)];
  auto &tower = g.w.objects[g.w.spawn(Tower, 1, a)];
  g.u.p = g.u.prev = g.u.anchor = b;
  int health = g.u.hp, stone = wall.hp;
  auto fire = [&](const Object &origin, bool high) {
    g.w.missiles.push_back({1, origin.id, g.id, g.w.tick, g.w.tick + 8, 7, a, b, high});
    g.step(8);
  };
  fire(bow, false);
  check(g.u.hp == health && wall.hp == stone - 1, "low arrow passed through wall");
  fire(tower, true);
  check(g.u.hp == health - 7 && wall.hp == stone - 1, "elevated shot did not clear masonry");
  // Destroy a real segment through the host's delayed damage path.
  auto &ram = g.w.objects[g.w.spawn(Ram, 1, p + Point{0, -2})];
  ram.order = {Task::Attack, wall.id, p};
  wall.hp = 10;
  g.w.sight[1].reveal(p, 12.f);
  g.until([&] { return !wall.alive(); }, 5);
  g.step();
  check(g.w.nav.clear(p), "breach stayed blocked");
}
} // namespace
int main() {
  plans();
  construction();
  cover();
  std::puts("Walls passed. Pricing, plans, construction, collision, repair, orientation and visibility.");
}
