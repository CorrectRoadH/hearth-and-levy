#include "town/conflict.hpp"
#include "town/siege.hpp"
#include "town_fixture.hpp"
#include <memory>
#include <thread>
using namespace town_test;

namespace {
constexpr int day = Community::day;
constexpr auto easy = ambition(Seat::Easy), normal = ambition(Seat::Normal), hard = ambition(Seat::Hard);
static_assert(hard.raids < normal.raids && normal.raids < easy.raids);
static_assert(hard.storms && hard.storms < normal.storms && !easy.storms && !easy.pacts);
static_assert(hard.pause < normal.pause && normal.pause < easy.pause);

// The day on which a founded computer town first goes to war for plunder, or zero.
int firstWar(Seat level, int days) {
  Settings s;
  s.seed = 200;
  s.slots[1] = {level, Faction::Medieval, 1, "Rival", true};
  auto w = std::make_unique<World>(s, Community::found);
  Community host(*w);
  for (int tick = 0; tick < days * day; ++tick) {
    host.step();
    if (host.view(1).war.declarations)
      return w->tick / day + 1;
  }
  return 0;
}

void openings() {
  int patient = 0, keen = 0;
  std::thread other([&] { patient = firstWar(Seat::Easy, easy.raids); });
  keen = firstWar(Seat::Hard, hard.raids + 8);
  other.join();
  check(!patient, "an easy rival came before its day");
  check(keen > hard.raids, "a hard rival came before its day or not at all");
}

// Two small towns in sight of each other. The second one has a yard for engines and a full barracks.
struct Siege {
  static Settings plan(Seat level) {
    auto s = config();
    s.fog = false;
    s.slots[1] = {level, Faction::Medieval, 1, "Rival", true};
    return s;
  }
  std::unique_ptr<World> world;
  std::unique_ptr<Community> host;
  explicit Siege(Seat level) {
    world = std::make_unique<World>(plan(level), [](World& w) {
      village(w);
      w.tick = (hard.storms + 1) * day + 9 * day / 24;
      const Point at = w.sides[1].capital;
      w.sides[1].stock = {400, 400, 200, 300};
      w.spawn(Barracks, 1, at + Point{9, -13});
      w.spawn(Armoury, 1, at + Point{0, -13});
      w.spawn(Farm, 1, at + Point{0, 15});
      for (int i = 0; i < 16; ++i)
        w.spawn(Guard, 1, at + Point{-12.f - 1.5f * float(i % 4), -4.f + 1.5f * float(i / 4)});
    });
    host = std::make_unique<Community>(*world);
  }
  int rams() const { return world->count(1, Ram, false); }
};

void storm() {
  Siege g(Seat::Hard);
  auto& w = *g.world;
  const auto& war = g.host->view(1).war;
  const auto& notice = g.host->view(0).war.incoming[1];
  const int hall = w.sides[0].base;
  int ordered = 0, declared = 0, lowest = w.objects[hall].hp;
  float apart = 0;
  for (int tick = 0; tick < 2 * day && w.sides[0].defeated < 0 && war.stage != WarStage::Recover; ++tick) {
    g.host->step();
    if (!ordered && std::ranges::any_of(g.host->view(1).adults, [&](const Resident& r) { return siegePost(w, r) != 0; }))
      ordered = w.tick;
    if (!declared && notice.tick) {
      declared = w.tick;
      check(notice.storm() && war.rival == 0 && war.site == Town, "a storm asked for goods");
      check(!g.host->request(0, {Verb::War, int(WarOrder::Settle), 1}).empty(), "a storm took terms");
    }
    if (w.valid(hall))
      lowest = std::min(lowest, w.objects[hall].hp);
    int ram = 0;
    for (int id : w.actors)
      if (w.objects[id].owner == 1 && w.objects[id].kind == Ram)
        ram = id;
    if (war.stage != WarStage::March || !ram || distance(w.objects[ram].p, war.objective) < 26)
      continue;
    for (const auto& r : g.host->view(1).adults)
      if (r.post.duty == Duty::Expedition && w.tick - war.since > 10 * tickRate)
        apart = std::max(apart, distance(w.objects[r.id].p, w.objects[ram].p));
  }
  std::printf("ram ordered %d, storm declared %d, hall down to %d, soldiers at most %.1f m from the ram\n", ordered, declared, lowest, apart);
  check(ordered && declared > ordered, "a strong town did not storm with a ram");
  check(lowest < spec(Town).hp / 2 || w.sides[0].defeated >= 0, "the storm never reached the town centre");
  check(apart < 24, "soldiers left the ram behind");
}

void restraint() {
  Siege g(Seat::Easy);
  for (int tick = 0; tick < day; ++tick) {
    g.host->step();
    check(!g.rams() && !g.host->view(0).war.incoming[1].storm(), "an easy rival stormed a town");
  }
}
}  // namespace

int main() {
  storm();
  restraint();
  openings();
  std::puts("Rival levels passed");
}
