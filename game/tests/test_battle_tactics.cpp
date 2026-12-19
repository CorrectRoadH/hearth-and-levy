#include "frontier_fixture.hpp"
#include "terrain.hpp"
#include <cstdio>

using namespace frontier_test;
using battle::pi;
using battle::Point;

namespace {
void layout(World &w) {
  w.managed = true;
  for (int i = 0; i < players; ++i) {
    auto &side = w.sides[i];
    if (i >= 2) {
      side.defeated = 0;
      continue;
    }
    side.capital = {i ? 48.f : -48.f, 22.f};
    side.base = w.spawn(Town, i, side.capital);
    side.stock = {1000, 0, 0, 1000};
  }
}

// Combat fixtures supply an already equipped, paid watch. Ordinary play
// trains these residents at real workplaces in the Frontier tests.
int soldier(World &w, Kind kind, int player, Point p) {
  auto &u = w.objects[w.spawn(kind, player, p)];
  while (!jobAllowed(Job::Archer, u.appearance))
    ++u.appearance;
  for (auto &piece : u.outfit.worn)
    piece.fit = battle::people::bodyFor(u.appearance);
  return u.id;
}

void staff(World &w, Community &host) {
  for (int seat = 0; seat < 2; ++seat) {
    int guards = 0, archers = 0;
    for (auto &r : const_cast<TownView &>(host.view(seat)).adults) {
      if (w.objects[r.id].kind == Trader) {
        r.job = Job::Trade;
        continue;
      }
      r.job = w.objects[r.id].kind == Bowman ? Job::Archer : Job::Watch;
      r.nextPay = Community::day / 4;
      ++(r.job == Job::Watch ? guards : archers);
    }
    issue(host, seat, {Verb::WatchPlan, int(WatchRule::Guards), guards});
    issue(host, seat, {Verb::WatchPlan, int(WatchRule::Archers), archers});
  }
  for (int i = 0; i < 4; ++i)
    host.step();
}

// A visible enemy stands behind a sealed ring. The automatic target must
// yield to an attackable segment. A movement order has no such authority.
void breach(float from, Verb order, bool opening) {
  World w(frontier(2, 913), layout);
  int raider = soldier(w, Guard, 0, {from, 0});
  int defender = soldier(w, Guard, 1, {3, 0});
  for (int i = -3; i <= 3; ++i) {
    for (auto x : {0.f, 11.04f}) {
      if (opening && i == 0 && x == 0)
        continue;
      auto &wall = w.objects[w.spawn(Wall, 1, {x, i * 1.84f})];
      wall.angle = wall.lastAngle = pi / 2;
    }
    if (i > -3 && i < 3) {
      w.spawn(Wall, 1, {5.52f + i * 1.84f, -5.52f});
      w.spawn(Wall, 1, {5.52f + i * 1.84f, 5.52f});
    }
  }
  w.rebuild();
  Community host(w);
  staff(w, host);
  issue(host, 1, {Verb::Hold, 0, 0, {}, {defender}});
  issue(host, 0, {order, 0, order == Verb::Target ? defender : 0, {7, 0}, {raider}});
  const auto &u = w.objects[raider];
  const int walls = w.count(1, Wall);
  bool entered = false;
  for (int i = 0; i < 55 * tickRate && w.valid(raider); ++i) {
    host.step();
    if (u.enemy && w.valid(u.enemy))
      check(w.visible(0, w.objects[u.enemy]), "attacked unseen wall");
    entered |= u.p.x > 0;
  }
  if (order == Verb::AttackMove && !opening)
    check(w.count(1, Wall) < walls && entered, "failed to breach a sealed perimeter");
  else {
    for (int id : w.structures)
      if (w.objects[id].kind == Wall)
        check(w.objects[id].hp == w.objects[id].maxHp, "unwanted breach");
    check(entered == opening, "ignored open route or walked through a wall");
    if (order == Verb::Target)
      check(u.order.target == defender, "replaced explicit target");
  }
}

enum class Fire { Target, Direct, RearRank, Platform };
int shoot(Kind cover, Fire mode, bool dodge = false) {
  auto s = frontier(2, 913);
  World w(s, layout);
  auto bow = soldier(w, Bowman, 0, {-5, 0});
  auto target = soldier(w, Guard, 1, {5, 0});
  int obstacle = 0;
  if (cover == Guard)
    obstacle = soldier(w, Guard, 0, {0, 0});
  else if (cover != Kind::Count) {
    obstacle = w.spawn(cover, cover == Tree ? -1 : 0, {0, 0});
    if (cover == Wall)
      w.objects[obstacle].angle = w.objects[obstacle].lastAngle = pi / 2;
    if (cover == Tower)
      w.objects[obstacle].delay = 100;
  }
  w.rebuild();
  Community host(w);
  staff(w, host);
  issue(host, 1, {Verb::Hold, 0, 0, {}, {target}});
  if (cover == Guard)
    issue(host, 0, {Verb::Hold, 0, 0, {}, {obstacle}});
  if (mode == Fire::Direct)
    issue(host, 0, {Verb::Possess, 0, bow});
  else if (mode == Fire::Target)
    issue(host, 0, {Verb::Target, 0, target, {}, {bow}});
  else if (mode == Fire::RearRank)
    issue(host, 0, {Verb::Hold, 0, 0, {}, {bow}});
  else {
    // A shot from within the tower starts on the platform. Only the
    // firing tower may be skipped, never a neighbour beside the lane.
    issue(host, 0, {Verb::Go, 0, 0, {-14, 0}, {bow}});
    w.missiles.push_back({0, bow, target, w.tick, w.tick + 5, 7, w.objects[obstacle].p,
                          w.objects[target].p, false});
  }
  const auto &v = w.objects[target];
  int flight = 0;
  for (int i = 0; i < 80; ++i) {
    if (mode == Fire::Direct)
      issue(host, 0, {Verb::Direct, i < drive::drawTicks ? int(drive::Attack) : 0, bow, {pi / 2, 0}});
    host.step();
    if (!flight && !w.missiles.empty()) {
      auto shot = w.missiles.front();
      flight = shot.arrive - shot.start;
      check(shot.from == bow && !shot.tower, "unexpected launcher");
      if (mode == Fire::RearRank) {
        shot.aimAtGroundPoint();
        check(w.objects[bow].strike == battle::Strike::overhead && flight >= 18 && shot.bowHeight(.5f) > eyeHeight(w.objects[obstacle]),
              "rear rank did not lob a volley");
      }
      if (dodge)
        issue(host, 1, {Verb::Go, 0, 0, {5, 12}, {target}});
    }
    if (flight && w.missiles.empty())
      break;
  }
  check(flight && w.missiles.empty(), "expected a complete flight");
  if (obstacle)
    check(w.objects[obstacle].hp == w.objects[obstacle].maxHp, "friendly fire");
  Guest(s).verify(w, host.view(0), 0);
  return v.maxHp - v.hp;
}

void archery() {
  for (auto mode : {Fire::Target, Fire::Direct}) {
    check(shoot(Kind::Count, mode) > 0, "open shot missed");
    for (auto cover : {Farm, Pasture})
      check(shoot(cover, mode) > 0, "field blocked an ordinary arrow");
    for (auto cover : {House, Tower, Guard, Wall, Tree})
      check(shoot(cover, mode) == 0, "arrow passed through cover");
  }
  check(shoot(Tower, Fire::Platform) == 7, "platform blocked its own launch");
  check(shoot(Guard, Fire::RearRank) > 0, "front rank silenced archers");
  check(!shoot(Guard, Fire::RearRank, true), "arrow tracked a dodging target after release");
}

int garrison(Kind cover) {
  auto s = frontier(2, 913);
  World w(s, layout);
  const int platform = w.spawn(Tower, 0, {-5, 0});
  int guard = soldier(w, Guard, 0, {-5, -2.5f});
  int target = soldier(w, Guard, 1, {5, 0});
  if (cover != Kind::Count) {
    int obstacle = w.spawn(cover, 0, {0, 0});
    if (cover == Tower)
      w.objects[obstacle].delay = 100;
  }
  w.rebuild();
  Community host(w);
  staff(w, host);
  issue(host, 1, {Verb::Hold, 0, 0, {}, {target}});
  issue(host, 0, {Verb::Target, 0, platform, {}, {guard}});
  bool fired = false;
  for (int i = 0; i < 80; ++i) {
    host.step();
    if (!w.missiles.empty()) {
      const auto &shot = w.missiles.front();
      check(shot.from == platform && shot.tower && w.objects[guard].inside == platform,
            "garrison did not fire from its own platform");
      fired = true;
    }
    if (fired && w.missiles.empty())
      break;
  }
  check(fired && w.missiles.empty(), "incomplete tower volley");
  return w.objects[target].maxHp - w.objects[target].hp;
}

void siege() {
  // Twelve seconds of concentrated fire must not overflow the guest limit
  // on lodged shafts. Actual bowmen fire across a continuous friendly wall.
  auto s = frontier(2, 913);
  World w(s, layout);
  std::vector<int> bows, guards;
  for (int i = 0; i < 80; ++i) {
    float z = (i - 39.5f) * .92f;
    bows.push_back(soldier(w, Bowman, 0, {-5, z}));
    guards.push_back(soldier(w, Guard, 1, {5, z}));
  }
  for (int i = -20; i <= 20; ++i) {
    auto &wall = w.objects[w.spawn(Wall, 0, {0, 1.84f * i})];
    wall.angle = wall.lastAngle = pi / 2;
  }
  w.rebuild();
  Community host(w);
  staff(w, host);
  issue(host, 0, {Verb::Hold, 0, 0, {}, bows});
  issue(host, 1, {Verb::Hold, 0, 0, {}, guards});
  Guest guest(s);
  int fired = 0;
  for (int i = 0; i < 12 * tickRate; ++i) {
    host.step();
    for (const auto &shot : w.missiles)
      fired += shot.start == w.tick;
    check(w.shafts.size() <= EmbeddedArrow::limit, "too many lodged arrows for a guest");
  }
  check(fired > EmbeddedArrow::limit && w.shafts.size() == EmbeddedArrow::limit,
        "wall did not receive a full volley");
  for (int id : guards)
    check(w.objects[id].hp == w.objects[id].maxHp, "friendly wall offered no cover");
  guest.verify(w, host.view(0), 0);
  check(guest.w.shafts.size() == w.shafts.size(), "guest lost the newest arrow impacts");
}

void recovery() {
  auto s = frontier(2, 913);
  World w(s, layout);
  const auto home = w.sides[0].capital;
  const int hall = w.sides[0].base;
  int patient = soldier(w, Guard, 0, home + Point{8, 0});
  int manual = soldier(w, Guard, 0, home + Point{8, -2});
  int held = soldier(w, Bowman, 0, home + Point{8, 2});
  int pilot = soldier(w, Guard, 0, home + Point{8, 4});
  w.rebuild();
  Community host(w);
  staff(w, host);
  const auto &t = host.view(0);
  for (auto id : {patient, manual, held, pilot})
    w.objects[id].hp = 10;
  issue(host, 0, {Verb::Hold, 0, 0, {}, {held}});
  issue(host, 0, {Verb::Target, 0, hall, {}, {manual}});
  issue(host, 0, {Verb::Possess, 0, pilot});
  Guest guest(s);
  bool admitted = false;
  auto &u = w.objects[patient];
  const int earned = t.find(patient)->earned;
  for (int i = 0; i < 48 * tickRate; ++i) {
    if (!(i % tickRate))
      issue(host, 0, {Verb::Direct, 0, pilot});
    host.step();
    if (u.inside && !admitted) {
      check(u.inside == hall && t.find(patient)->post.duty == Duty::Shelter, "missed recovery posting");
      guest.verify(w, t, 0);
      admitted = true;
    }
  }
  check(admitted && !u.inside && u.hp == u.maxHp && t.find(patient)->post.duty == Duty::Patrol &&
            t.find(patient)->earned > earned,
        "wounded guard never recovered on paid duty");
  const auto &stationed = w.objects[manual];
  check(stationed.inside == hall && stationed.hp == stationed.maxHp &&
            t.find(manual)->post.duty == Duty::Field,
        "recovery released a manual garrison");
  check(w.objects[held].order.task == Task::Guard && w.objects[held].hp == 10 &&
            w.objects[pilot].controlled() && w.objects[pilot].hp == 10,
        "recovery overrode an explicit order or player control");
  guest.verify(w, t, 0);
}

void capacity() {
  World w(frontier(2, 913), layout);
  const auto home = w.sides[0].capital;
  const int tower = w.spawn(Tower, 0, home + Point{17, 0});
  for (int i = 0; i < 6; ++i)
    soldier(w, i % 2 ? Bowman : Guard, 0, home + Point{12.f, i - 2.5f});
  w.rebuild();
  Community host(w);
  staff(w, host);
  for (auto &r : host.view(0).adults)
    w.objects[r.id].hp = 10;
  for (int i = 0; i < 8 * tickRate; ++i) {
    host.step();
    int reserved = int(w.objects[tower].sheltered.size());
    for (auto &r : host.view(0).adults) {
      const auto &u = w.objects[r.id];
      reserved += u.order.task == Task::Garrison && u.order.target == tower;
    }
    check(reserved <= garrisonLimit(Tower), "wounded soldiers overbooked a tower");
  }
  check(w.objects[tower].sheltered.size() == 4 && w.objects[w.sides[0].base].sheltered.size() == 2,
        "overflow did not recover at the town centre");
}

void safePassage(Kind passer, bool protectedRoute, bool focus) {
  World w(frontier(2, 913), layout);
  int bow = soldier(w, Bowman, 0, {-5, 0});
  int target = soldier(w, Guard, 1, {5, 0});
  int crossing = soldier(w, passer, 1, {0, 0});
  w.rebuild();
  Community host(w);
  staff(w, host);
  issue(host, 1, {Verb::Hold, 0, 0, {}, {target, crossing}});
  auto &other = w.objects[crossing];
  if (protectedRoute) {
    if (passer == Trader)
      other.tradePartner = 0;
    else
      other.order.passage = 0;
  }
  issue(host, 0, {Verb::Target, 0, focus ? crossing : target, {}, {bow}});
  bool released = false;
  for (int tick = 0; tick < 80; ++tick) {
    host.step();
    if (!released && !w.missiles.empty()) {
      released = true;
      // A new order cannot change the original intention in mid-flight.
      issue(host, 0, {Verb::Go, 0, 0, {-14, 0}, {bow}});
    }
    if (released && w.missiles.empty())
      break;
  }
  check(released && w.objects[target].hp == w.objects[target].maxHp, "arrow crossed a passer-by");
  check((other.hp < other.maxHp) == (focus || !protectedRoute),
        "incidental hit broke passage or deliberate attack was suppressed");
}

void standDown() {
  World w(frontier(2, 913), layout);
  auto home = w.sides[0].capital;
  w.objects[w.sides[0].base].delay = 200;
  int bow = soldier(w, Bowman, 0, home + Point{8, 0});
  int guard = soldier(w, Guard, 1, home + Point{36, 0});
  w.rebuild();
  Community host(w);
  staff(w, host);
  auto &envoy = w.objects[guard];
  envoy.p = envoy.prev = home + Point{18, 0};
  w.sight[0].reveal(envoy.p, 2.f);
  issue(host, 1, {Verb::Hold, 0, 0, {}, {guard}});
  for (int i = 0; i < 60 && w.missiles.empty(); ++i)
    host.step();
  check(!w.missiles.empty() && w.objects[bow].order.response && !w.missiles.front().focused,
        "expected the town watch to fire automatically");
  // Signed terms take effect while the first arrow is still airborne.
  envoy.order.passage = 0;
  for (int i = 0; i < 3 * tickRate; ++i)
    host.step();
  check(envoy.hp == envoy.maxHp && !w.objects[bow].enemy && !w.objects[bow].order.response,
        "watch hit or pursued a protected envoy");
}
void verifyPath(World &w, const TownView &town, const Settings &s) {
  Guest guest(s);
  guest.verify(w, town, 0);
  check(guest.w.missiles.size() == 1, "missing low flight");
  auto shot = guest.w.missiles.front();
  check(shot.low && !shot.focused && !shot.target && !shot.tower && !shot.draw,
        "missing trajectory or leaked targeting intent");
  shot.aimAtGroundPoint();
  check(std::abs(shot.bowHeight(1.f) - battle::heightAt(shot.b.x, shot.b.z) - .12f) < .001f,
        "guest did not aim at the foundation");

  auto bytes = snapshot(w, town, 0).data;
  wire::Writer marker(wire::Message::View);
  marker.data.clear();
  marker.small(shot.from);
  marker.byte(shot.owner);
  marker.byte(2);
  marker.integer(shot.start);
  marker.integer(shot.arrive);
  marker.point(shot.a);
  marker.point(shot.b);
  marker.byte(0);
  auto record = std::ranges::search(bytes, marker.data);
  check(!record.empty(), "low flight was not encoded");
  auto refused = [&] {
    try {
      Guest invalid(s);
      wire::Reader r(bytes);
      receiveView(r, invalid.w, invalid.ledger, 0);
    } catch (const wire::Error &) {
      return true;
    }
    return false;
  };
  record[3] = 3;
  check(refused(), "invalid projectile path accepted");
  record[3] = 2;
  record.back() = drive::drawTicks;
  check(refused(), "accepted an aimed-low shot with a second trajectory");
}

void lowShot(Kind kind, bool automatic, bool blocked) {
  auto s = frontier(2, 913);
  World w(s, layout);
  int bow = soldier(w, Bowman, 0, {-5, 0});
  int site = w.spawn(kind, 1, {5, 0}, kind == Farm || kind == Pasture);
  if (blocked)
    w.spawn(House, 0, {0, 0});
  w.rebuild();
  Community host(w);
  staff(w, host);
  if (automatic)
    issue(host, 0, {Verb::AttackMove, 0, 0, {12, 0}, {bow}});
  else
    issue(host, 0, {Verb::Target, 0, site, {}, {bow}});
  int health = w.objects[site].hp;
  for (int i = 0; i < 60 && w.missiles.empty(); ++i)
    host.step();
  check(w.missiles.size() == 1 && w.missiles.front().low && w.missiles.front().target == site,
        "failed to aim at ground-level work");
  if (!automatic && kind == Farm && !blocked)
    verifyPath(w, host.view(0), s);
  for (int i = 0; i < 15 && !w.missiles.empty(); ++i)
    host.step();
  check(w.missiles.empty() && (w.objects[site].hp < health) == !blocked,
        "missed exposed work or pierced cover");
}

bool aimAtField(float pitch) {
  World w(frontier(2, 913), layout);
  int bow = soldier(w, Bowman, 0, {-5, 0});
  int field = w.spawn(Farm, 1, {5, 0});
  w.rebuild();
  Community host(w);
  staff(w, host);
  issue(host, 0, {Verb::Possess, 0, bow});
  for (int i = 0; i <= drive::drawTicks; ++i) {
    issue(host, 0, {Verb::Direct, i < drive::drawTicks ? int(drive::Attack) : 0, bow, {pi / 2, pitch}});
    host.step();
  }
  check(w.missiles.size() == 1 && !w.missiles.front().target && !w.missiles.front().low,
        "free aim acquired a building automatically");
  for (int i = 0; i < tickRate && !w.missiles.empty(); ++i)
    host.step();
  return w.objects[field].hp < w.objects[field].maxHp;
}

void parapet() {
  World w(frontier(2, 913), layout);
  int bow = soldier(w, Bowman, 0, {-5, 0});
  int wall = w.spawn(Wall, 1, {0, 0});
  w.objects[wall].angle = w.objects[wall].lastAngle = pi / 2;
  w.rebuild();
  Community host(w);
  staff(w, host);
  issue(host, 0, {Verb::Hold, 0, 0, {}, {bow}});
  // Enter the slab above its top, then descend through the parapet in
  // the second half of the sweep. The shaft must rest on real masonry.
  float top = battle::heightAt(0, 0) + 2.54f;
  Missile arrow{0, bow, 0, w.tick, w.tick + 6, 0, {-5, 0}, {5, 0}, false};
  arrow.draw = 1;
  arrow.startHeight = top + 1;
  arrow.endHeight = top - 1;
  w.missiles.push_back(arrow);
  for (int i = 0; i < 6; ++i)
    host.step();
  check(w.shafts.size() == 1 && w.shafts[0].surface == wall, "missed the parapet");
  const auto &hit = w.shafts[0];
  check(std::abs(hit.height - top) < .002f && hit.p.x > .5f && hit.p.x < .604f,
        "descending shaft lodged in midair");
}

void spearReach() {
  World w(frontier(2, 913), layout);
  int spear = soldier(w, Spear, 0, {-1.1f, 0});
  int guard = soldier(w, Guard, 1, {1.1f, 0});
  for (int i = -5; i <= 5; ++i) {
    auto &b = w.objects[w.spawn(Wall, 1, {0, i * 1.84f})];
    b.angle = b.lastAngle = pi / 2;
  }
  w.rebuild();
  Community host(w);
  staff(w, host);
  auto &u = w.objects[spear];
  auto &v = w.objects[guard];
  u.p = u.prev = {-1.1f, 0};
  v.p = v.prev = {1.1f, 0};
  issue(host, 1, {Verb::Hold, 0, 0, {}, {guard}});
  issue(host, 0, {Verb::Target, 0, guard, {}, {spear}});
  bool rounded = false;
  for (int i = 0; i < 15 * tickRate && v.hp == v.maxHp; ++i) {
    host.step();
    rounded |= std::abs(u.p.z) > 9.2f;
    check(rounded || (v.hp == v.maxHp && u.swing < 0), "spear thrust through a solid wall");
  }
  check(rounded && v.hp < v.maxHp && u.order.target == guard, "abandoned target instead of rounding wall");
}

} // namespace
int main() try {
  breach(-4, Verb::AttackMove, false);
  breach(-32, Verb::AttackMove, false);
  breach(-4, Verb::Go, false);
  breach(-4, Verb::Target, false);
  breach(-4, Verb::AttackMove, true);
  archery();
  check(garrison(Kind::Count) > 0, "garrison blocked its own tower shot");
  for (auto cover : {House, Tower})
    check(!garrison(cover), "tower shot ignored friendly cover");
  siege();
  recovery();
  capacity();
  safePassage(Guard, false, false);
  for (auto kind : {Guard, Trader}) {
    safePassage(kind, true, false);
    safePassage(kind, true, true);
  }
  standDown();
  for (auto target : {Farm, Pasture, Wall, Palisade, Gate, House}) {
    lowShot(target, false, false);
    lowShot(target, true, false);
    lowShot(target, false, true);
  }
  check(aimAtField(-.06f) && !aimAtField(.06f), "free aim ignored the height of a field");
  parapet();
  spearReach();
  std::puts("Battle tactics passed. Breach, melee cover, low shots, parapets, tower fire, "
            "siege snapshots, recovery and safe conduct.");
} catch (const std::exception &e) {
  std::fprintf(stderr, "%s\n", e.what());
  return 1;
}
