// test_field_armies [--full [seed] | --shots seed art-directory output-directory]
// One host and three TCP guests. Each seat starts with civilians, and only
// public commands can set staffing, gather troops or direct the attack.
#include "frontier_fixture.hpp"
#include "field_views.hpp"
#include "rts/session.hpp"
#include <chrono>
#include <cstdio>
#include <memory>
#include <thread>
using namespace frontier_test;
namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

struct Match {
  Session seats[players];
  Session &host = seats[0];
  std::array<Service, players> jobs;
  std::array<Command, players> armies;
  int tick = 0;

  template <class Complete> void wait(Complete done) {
    auto end = Clock::now() + 10s;
    while (!done()) {
      check(Clock::now() < end, "network timeout");
      for (auto &s : seats)
        if (s.online())
          s.update(0);
      std::this_thread::yield();
    }
  }

  void collect() {
    for (int i = 1; i < players; ++i) {
      auto &s = seats[i];
      s.update(0);
      auto complete = [&] { return s.verified == unsigned(tick + 1); };
      if (!complete()) {
        wait([&] {
          check(s.online(), "lost guest");
          return complete();
        });
      }
      check(s.world && s.world->tick == tick && s.local == i, "missed an update");
      const auto &visible = s.world->sides[i];
      const auto &actual = host.world->sides[i];
      check(visible.stock == actual.stock && visible.ore == actual.ore, "private balances diverged");
      if (tick % tickRate == 0) {
        for (int k = 0; k < players; ++k)
          if (k != i)
            check(!s.world->sides[k].base && !s.world->sides[k].stock[0] && !s.world->sides[k].ore,
                  "foreign store leaked");
        for (int id : s.world->actors) {
          auto &u = s.world->objects[id];
          check(u.arms == host.world->objects[id].arms, "visible equipment mismatch");
          if (u.owner != i)
            check(!s.ledger()->find(id) && !u.inside && !u.load && host.world->sight[i].at(u.p) == 2,
                  "foreign household or hidden actor leaked");
        }
      }
    }
  }

  void start(uint32_t seed, bool full) {
    auto settings = frontier(players, seed);
    for (int i = 1; i < players; ++i)
      settings.slots[i].seat = Seat::Open;
    host.settings = settings;
    check(host.host(0, true), "cannot listen");
    for (int i = 1; i < players; ++i) {
      auto &s = seats[i];
      check(s.join("127.0.0.1:" + std::to_string(host.port()), "Town " + std::to_string(i + 1),
                   settings.slots[i].faction),
            "cannot dial");
      wait([&] { return s.mode == Mode::Guest; });
      check(s.local == i, "unexpected seat");
      auto slot = s.settings.slots[i];
      slot.ready = true;
      s.ready(slot);
      wait([&] { return host.settings.slots[i].seat == Seat::Human && host.settings.slots[i].ready; });
    }
    check(host.start(), "failed to start four-town game");
    collect();
    for (auto &s : seats) {
      check(s.ledger()->adults.size() == 64 && s.ledger()->families.size() == 32 &&
                !s.world->count(s.local, Guard) && !s.world->count(s.local, Bowman),
            "invalid founding population");
      s.command({Verb::WatchPlan, int(WatchRule::Guards), full ? 42 : 14});
      s.command({Verb::WatchPlan, int(WatchRule::Archers), full ? 18 : 7});
      s.command({Verb::Reserve, int(Resource::Sword), full ? 8 : 6});
    }
  }

  void step() {
    host.update(1. / tickRate);
    ++tick;
    check(host.world->tick == tick && !host.world->finished(), "match ended too soon");
    collect();
    for (int i = 0; i < players; ++i) {
      const auto &t = *seats[i].ledger();
      jobs[i].inspect(*seats[i].world, t);
      check(!t.war.declarations, "consulting council declared war without authorisation");
      check(int(t.adults.size()) == host.world->sides[i].population, "private roster mismatch");
    }
  }

  int rally() {
    int field = 0, reserve = 0, forged = 0, trained = 0, residents = 0, trips = 0;
    for (int i = 0; i < players; ++i) {
      auto &s = seats[i];
      const auto &t = *s.ledger();
      const auto &economy = jobs[i];
      const auto &side = s.world->sides[i];
      check(t.watch.guards && t.watch.archers && t.harvests && t.mealsCooked && side.trips &&
                economy.forged && economy.paid,
            "no production, pay or trade");
      check(!host.world->sides[i].slain, "automatic border conflict before attack");
      auto &cmd = armies[i];
      cmd.verb = Verb::Go;
      cmd.p = {i % 2 ? 15.f : -15.f, i < 2 ? -6.f : 6.f};
      int guards = 0, bows = 0;
      for (const auto &r : t.adults) {
        auto &u = s.world->objects[r.id];
        if (!military(u.kind) || !u.active() || u.controlled() || r.unpaidSince || r.visit.active() ||
            r.agreement.active() || u.load || r.post.duty == Duty::Expedition)
          continue;
        // The first two guards and one archer keep their original posts.
        bool home = u.bow() ? ++bows <= 1 : ++guards <= 2;
        if (home)
          continue;
        cmd.ids.push_back(r.id);
      }
      check(guards > 3 && bows > 1 && cmd.ids.size() <= maxSelection, "no ready mixed force");
      field += int(cmd.ids.size());
      reserve += economy.serving - int(cmd.ids.size());
      trained += economy.trained;
      forged += economy.forged;
      residents += int(t.adults.size());
      for (auto &f : t.families)
        residents += int(f.children.size());
      trips += side.trips;
      s.command({Verb::Formation, int(Formation::Line)});
      s.command(cmd);
    }
    std::printf("Rally at %d s. %d residents, %d trained, %d kits forged, %d cart trips, %d marched, %d "
                "remained.\n",
                tick / tickRate, residents, trained, forged, trips, field, reserve);
    return field;
  }

  void fight(bool full, FieldViews *camera) {
    int field = rally();
    check(field >= (full ? 120 : 44), "unexpected army shortage");
    for (int n = 0; n < 24 * tickRate; ++n)
      step();
    for (int i = 0; i < players; ++i) {
      auto &cmd = armies[i];
      cmd.verb = Verb::AttackMove;
      cmd.p.x *= -1;
      seats[i].command(cmd);
    }
    int peak = 0, casualties = 0, shooters = 0, flights = 0, strikes = 0;
    for (int n = 0; n < 45 * tickRate; ++n) {
      step();
      const auto &w = *host.world;
      for (auto &m : w.missiles)
        if (!m.tower && m.start == w.tick) {
          ++flights;
          shooters |= 1 << m.owner;
        }
      int engaged = 0;
      for (auto &cmd : armies)
        for (int id : cmd.ids) {
          auto &u = w.objects[id];
          if (!u.active() || !u.enemy)
            continue;
          check(w.enemy(u.owner, w.objects[u.enemy].owner), "allied combat");
          ++engaged;
          if ((u.kind == Guard || u.kind == Spear) && u.swing == w.tick)
            ++strikes;
        }
      peak = std::max(peak, engaged);
      if (camera)
        camera->sample(w, n);
    }
    int views = 0;
    for (int i = 0; i < players; ++i) {
      auto &s = seats[i];
      views += s.verified;
      for (int id : armies[i].ids)
        if (!host.world->valid(id)) {
          check(!s.ledger()->find(id), "fallen soldier remained on the payroll");
          ++casualties;
        }
    }
    std::printf(
        "Field battle. %d engaged at once, %d arrows, %d melee attacks, %d casualties, %d TCP views.\n",
        peak, flights, strikes, casualties, views);
    check(shooters == (1 << players) - 1 && strikes && peak >= field / 2 && casualties >= field / 4,
          "no sustained battle");
    check(views == 3 * (tick + 1), "dropped updates");
  }
};
} // namespace
int main(int argc, char **argv) try {
  bool shots = argc == 5 && std::string_view(argv[1]) == "--shots";
  check(shots || argc == 1 || ((argc == 2 || argc == 3) && std::string_view(argv[1]) == "--full"),
        "test_field_armies [--full [seed] | --shots seed art-directory output-directory]");
  std::unique_ptr<FieldViews> camera;
  if (shots)
    camera = std::make_unique<FieldViews>(argv[3], argv[4]);
  auto start = Clock::now();
  auto game = std::make_unique<Match>();
  bool full = argc > 1;
  game->start(argc > 2 ? number(argv[2]) : 913u, full);
  for (int n = 0; n < (full ? 1440 : 300) * tickRate; ++n)
    game->step();
  game->fight(full, camera.get());
  std::printf("%.3f s wall time including three network clients.\n",
              std::chrono::duration<double>(Clock::now() - start).count());
} catch (const std::exception &e) {
  std::fprintf(stderr, "Field army test failed. %s\n", e.what());
  return 1;
}
