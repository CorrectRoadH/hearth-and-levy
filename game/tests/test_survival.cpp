#include "frontier_fixture.hpp"
#include "terrain.hpp"
#include <cstdio>

using namespace frontier_test;
namespace {
Settings match(int seats = 2, Map map = Map::Plains) {
  auto s = frontier(seats, 913);
  s.map = map;
  s.fog = false;
  return s;
}

// Resolve the whole volley through the host. In particular, the last
// casualty must count before the next one-second household update.
void hit(World &w, int shooter, int id) {
  const auto &victim = w.objects[id];
  check(victim.active(), "target already inside or dead");
  // This fixture supplies launch power. A hand bow loses two thirds of
  // its force against structures before impact armour is deducted.
  int force = victim.hp + w.armour(victim) + (victim.shield() ? 4 : 0);
  if (building(victim.kind) || victim.kind == Kind::Ram)
    force *= 3;
  Missile shot{shooter, w.sides[shooter].base, id, w.tick, w.tick + 1, force,
               victim.p + battle::Point{.1f, 0}, victim.p, false};
  shot.draw = 1.f;
  shot.startHeight = shot.endHeight = battle::heightAt(victim.p.x, victim.p.z) + 1.f;
  w.missiles.push_back(shot);
}

void lastAdults(World &w, const Community &host, int shooter, int seat) {
  for (const auto &r : host.view(seat).adults)
    hit(w, shooter, r.id);
}

void verify(const World &w, const Community &host) {
  for (int seat = 0; seat < w.config.count(); ++seat) {
    Guest guest(w.config);
    guest.verify(w, host.view(seat), seat);
    check(guest.w.winner == w.winner && guest.w.sides[seat].defeated == w.sides[seat].defeated,
          "guest result differs from host");
  }
}

void teams() {
  World w(match(3), Community::found);
  Community host(w);
  host.step();
  check(!w.finished() && !w.objects[w.sides[0].base].complete(), "unfinished founding camp forfeited");
  lastAdults(w, host, 1, 0);
  host.step();
  check(!w.finished() && w.sides[0].defeated == w.tick && !w.valid(w.sides[0].base) &&
            host.view(0).adults.empty() && !w.sides[0].population,
        "lost town ended a teammate's game");
  verify(w, host);
  lastAdults(w, host, 2, 1);
  host.step();
  check(w.winner == w.config.slots[2].team && w.sides[2].defeated < 0, "wrong surviving team");
  verify(w, host);
}

void draw() {
  World w(match(), Community::found);
  Community host(w);
  lastAdults(w, host, 0, 1);
  lastAdults(w, host, 1, 0);
  host.step();
  check(w.winner == players && w.sides[0].defeated == w.tick && w.sides[1].defeated == w.tick,
        "simultaneous loss favored a seat");
  verify(w, host);
}

void orphan(bool vacantHome) {
  World w(match(2, Map::Frontier), Community::found);
  Community host(w);
  auto &t = const_cast<TownView &>(host.view(1));
  auto &family = t.families.front();
  const auto parents = std::array{t.adults[0].id, t.adults[1].id};
  family.children.push_back({0, parents});
  family.inheritance[Resource::Stone] = 3;
  const int oldHome = family.house;
  // The family loses its own home shortly before the child's third birthday.
  // A new foundation is unusable without an adult to finish it.
  w.tick = 3 * Community::day - 2 * tickRate;
  w.spawn(House, 1, {0, 56}, false);
  for (const auto &home : t.homes)
    if (!vacantHome || home.house == oldHome)
      hit(w, 0, home.house);
  lastAdults(w, host, 0, 1);
  host.step();
  check(t.adults.empty() && !w.valid(oldHome), "household survived the volley");
  verify(w, host);
  if (!vacantHome) {
    check(w.winner == 0 && t.homes.empty() && w.sides[1].defeated == w.tick, "unrecoverable town remained");
    return;
  }
  check(!w.finished() && t.families.size() == 1, "displaced orphan was eliminated");
  while (w.tick < 3 * Community::day - 1 && !w.finished())
    host.step();
  check(!w.finished() && t.adults.empty() && w.valid(t.families[0].house), "rehousing or age check failed");
  host.step();
  check(t.adults.size() == 1 && t.adults[0].parents == parents && t.families[0].children.empty() &&
            w.sides[1].population == 1 && w.objects[t.adults[0].id].kind == Worker,
        "surviving child did not grow into a worker");
  int worker = t.adults[0].id;
  int tree = w.nearest(-1, w.objects[worker].p, Tree);
  issue(host, 1, {Verb::Stop, 0, 0, {}, {worker}});
  issue(host, 1, {Verb::Target, 0, tree, {}, {worker}});
  for (int n = 0; n < 34 * tickRate && !w.sides[1].collected[1]; ++n)
    host.step();
  check(w.sides[1].collected[1] > 0 && t.adults[0].possessions[Resource::Stone] >= 3,
        "recovered household could not inherit or deliver work");
  verify(w, host);
}

void duty() {
  World w(match(2, Map::Frontier), Community::found);
  Community host(w);
  auto &town = const_cast<TownView &>(host.view(0));
  // Two households have an extra adult. The first candidate for moving
  // out still owes a shift to their original household.
  const auto size = town.adults.size();
  auto &worker = town.adults[size - 2];
  worker.family = 0;
  town.adults[size - 3].family = 1;
  auto &debt = town.families.front().civic;
  debt.duty = debt.refusals = 1;
  int tree = w.nearest(-1, w.objects[worker.id].p, Tree);
  issue(host, 0, {Verb::Target, 0, tree, {}, {worker.id}});
  worker.agreement.conscripted = true;
  auto homes = town.families.size();
  for (int i = 0; i < tickRate; ++i)
    host.step();
  check(town.families.size() == homes + 1 && worker.family == 0 && worker.agreement.conscripted,
        "a new family inherited someone else's duty");
  verify(w, host);
}

void sandbox() {
  World w(match(), [](World &world) {
    world.managed = true;
    for (int seat = 0; seat < players; ++seat) {
      if (seat >= 2)
        world.sides[seat].defeated = 0;
      else
        world.sides[seat].base = world.spawn(Town, seat, {seat ? 46.f : -46.f, 0});
    }
  });
  Community host(w);
  host.step();
  check(!w.finished(), "an empty combat layout needs no households");
}
} // namespace

int main() try {
  teams();
  draw();
  orphan(false);
  orphan(true);
  duty();
  sandbox();
  std::puts("Settlement survival, heirs, team victory, simultaneous defeat and guest results passed.");
} catch (const std::exception &e) {
  std::fprintf(stderr, "%s\n", e.what());
  return 1;
}
