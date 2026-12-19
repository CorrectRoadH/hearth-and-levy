#include "rts/session.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <set>
using namespace battle::rts;
using enum Kind;
using namespace std::chrono_literals;
namespace {
void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "Raid failed: %s\n", what);
    std::exit(1);
  }
}
constexpr int duration = 1100 * tickRate;
struct Commander {
  bool ready = false, started = false, ordered = false, flight = false, seen = false, atRange = false,
       atBarracks = false;
  int last = -1, household = 0;
  bool policies = false, watch = false;
  std::vector<int> force;
  void update(Session &s) {
    if (!ready && s.mode == Mode::Guest) {
      auto p = s.settings.slots[s.local];
      p.ready = true;
      s.ready(p);
      ready = true;
    }
    auto *t = s.ledger();
    if (!s.world || !t || t->adults.empty() || last == s.world->tick)
      return;
    auto &w = *s.world;
    last = w.tick;
    if (!started) {
      started = true;
      check(!w.count(0, Town) && !w.sides[0].base, "rival town visible before scouting");
      check(w.count(1, Guard) + w.count(1, Bowman) == 0, "free soldiers");
      s.command({Verb::WatchPlan, int(WatchRule::Guards), 1});
      s.command({Verb::WatchPlan, int(WatchRule::Archers), 2});
      s.command({Verb::Pledge, int(Job::Archer), 2});
      s.command({Verb::Pledge, int(Job::Watch), 1});
      s.command({Verb::Reserve, int(Resource::Kit), 3});
      s.command({Verb::Reserve, int(Resource::Wood), 155});
    }
    if (!household && w.tick > 120 * tickRate) {
      for (auto &f : t->families)
        if (f.house) {
          Command order{Verb::Household, int(HouseRule::Savings), 5, {}, {f.house}};
          order.serial = household = f.id;
          s.command(order);
          break;
        }
    }
    if (auto *f = t->household(household))
      policies |= f->policy.savings == 5;
    watch |= t->watch.guards == 1 && t->watch.archers == 2;
    for (auto &r : t->adults) {
      auto &u = w.objects[r.id];
      if (!r.agreement.kit || !u.inside)
        continue;
      atRange |= w.objects[u.inside].kind == Range;
      atBarracks |= w.objects[u.inside].kind == Barracks;
    }
    for (auto &arrow : w.missiles)
      if (arrow.owner == s.local && !arrow.tower)
        flight = true;
    for (auto id : w.actors)
      if (w.objects[id].owner == 0) {
        seen = true;
        check(!t->find(id) && !w.objects[id].load, "foreign resident exposed");
      }
    if (ordered)
      return;
    if (w.count(1, Guard) < 1 || w.count(1, Bowman) < 2)
      return;
    for (auto &r : t->adults)
      if (military(w.objects[r.id].kind))
        force.push_back(r.id);
    // March toward the opposite flank using the sentry's own starting position.
    // No guest access to hidden enemies, the host ledger or the world generator.
    auto origin = w.sides[s.local].capital;
    s.command({Verb::AttackMove, 0, 0, {-origin.x + 5.f, origin.z + 4.f}, force});
    ordered = true;
    std::printf("Guest sent %zu trained residents at %.2f s, %d archers, %d guard(s).\n", force.size(),
                w.tick * tickSeconds, w.count(1, Bowman), w.count(1, Guard));
  }
  void finish(Session &s) {
    std::printf("Guest received %u snapshots, training range %d barracks %d, contact %d archery %d.\n",
                s.verified, atRange, atBarracks, seen, flight);
    check(s.ledger()->raidTick < 0, "fighting abroad raised a home alarm");
    check(policies && watch, "guest town orders failed to replicate");
    check(ordered && atRange && atBarracks, "guest failed to train a mixed force");
    check(flight && seen, "guest saw no ranged combat");
    check(s.verified == unsigned(s.world->tick + 1), "guest skipped a snapshot");
  }
};
struct Observer {
  int archers = 0, guards = 0, arrows = 0, townShots = 0, raid = -1, firstGuard = -1, alarm = 0,
      imports = 0, pay = 0, forged = 0, rations = 0;
  std::set<int> fled, safe, patrolled, responded, defended;
  int mortar = 0, damage = 0, casualties = 0, prior = 0, maxMemory = 0, firstSight = -1;
  void sample(Session &s) {
    auto &w = *s.world;
    auto &t = *s.ledger();
    if (w.tick == prior)
      return;
    prior = w.tick;
    auto &city = w.sides[0];
    for (auto id : w.actors) {
      auto &u = w.objects[id];
      if (u.owner != 1 || !u.alive())
        continue;
      if (military(u.kind) && w.visible(0, u) && firstSight < 0)
        firstSight = w.tick;
    }
    for (auto &arrow : w.missiles)
      if (arrow.start == w.tick) {
        if (arrow.owner == 1 && !arrow.tower)
          ++arrows;
        if (arrow.owner == 0 && arrow.tower)
          ++townShots;
      }
    for (auto &r : t.adults) {
      auto &u = w.objects[r.id];
      if (u.hurt == w.tick)
        ++damage;
      if (r.post.duty == Duty::Shelter) {
        fled.insert(u.id);
        if (u.inside)
          safe.insert(u.id);
      }
      if (r.post.duty == Duty::Patrol)
        patrolled.insert(u.id);
      if (r.post.duty == Duty::Respond) {
        responded.insert(u.id);
        if (u.enemy && u.swing >= 0)
          defended.insert(u.id);
      }
    }
    for (auto &item : t.history)
      if (item.tick == w.tick) {
        if (item.reason == Entry::Rations && item.resident && w.valid(item.resident) &&
            military(w.objects[item.resident].kind))
          rations += item.quantity;
        if (item.good != Resource::Kit)
          continue;
        if (item.reason == Entry::Forged)
          forged += item.quantity;
        if (item.reason == Entry::Imported)
          imports += item.quantity;
        if (item.reason == Entry::Wages && item.quantity == 0)
          pay += item.coins;
      }
    for (int id : w.structures)
      if (w.objects[id].owner == 0 && w.objects[id].hurt == w.tick)
        ++mortar;
    casualties = std::max(casualties, w.sides[1].slain);
    if (city.warning >= 0 && raid < 0)
      raid = w.tick;
    if (w.tick % tickRate)
      return;
    for (auto &f : t.families)
      maxMemory = std::max(maxMemory, f.memory);
    if (raid >= 0) {
      alarm = std::max(alarm, t.market.wanted[Resource::Kit]);
      guards = std::max(guards, w.count(0, Guard));
      archers = std::max(archers, w.count(0, Bowman));
      if (guards && firstGuard < 0)
        firstGuard = w.tick;
    }
    if (raid >= 0)
      check(t.watch.guards == 0 && t.watch.archers == 0 && t.bonus[int(Job::Watch)] == 0 &&
                t.bonus[int(Job::Archer)] == 0,
            "guest orders changed defending town");
  }
  void finish(Session &s) {
    std::printf("Host at tick %d, first sight %d alarm %d, enemy arrows %d counterfire %d, resident hits "
                "%d building hits %d casualties %d, fled %zu sheltered %zu, memory %d kits wanted %d "
                "volunteer guard %d archer %d firstGuard %d\n",
                s.world->tick, firstSight, raid, arrows, townShots, damage, mortar, casualties, fled.size(),
                safe.size(), maxMemory, alarm, guards, archers, firstGuard);
    std::printf("Host patrols %zu responded %zu fought %zu, imports %d paid %d, host kills %d.\n",
                patrolled.size(), responded.size(), defended.size(), imports, pay, s.world->sides[0].slain);
    check(raid >= 0 && arrows && damage + mortar > 0 && maxMemory > 25, "no attack or raid response");
    check(!safe.empty() && alarm > 0, "no shelter or demand for protective equipment");
    check(guards && firstGuard >= raid && !responded.empty() && !defended.empty(),
          "no volunteer counterattack");
    check(imports + forged >= guards && (!patrolled.empty() || !s.world->count(0, Guard)),
          "unfunded or idle watch");
    check(pay || rations, "no watch pay or service rations");
    check(s.world->sides[0].slain > 0, "no attacker stopped");
  }
};
void start(Session &host) {
  check(host.host(0, true), "listen");
  host.settings.slots[1].seat = Seat::Open;
  std::printf("LISTENING %d\n", host.port());
  std::fflush(stdout);
}
void join(Session &guest, int port) {
  check(guest.join("127.0.0.1:" + std::to_string(port), "Invader", Faction::Medieval), "join");
}
} // namespace
int main(int argc, char **argv) {
  check(argc == 1 ||
            (argc == 3 && (std::string_view(argv[1]) == "host" || std::string_view(argv[1]) == "guest")),
        "usage: test_raid [host 0 | guest PORT]");
  bool both = argc == 1;
  bool server = both || std::string_view(argv[1]) == "host";
  bool client = both || !server;
  Session h, g;
  if (server)
    start(h);
  if (client)
    join(g, both ? h.port() : std::atoi(argv[2]));
  Commander commander;
  Observer observer;
  auto end = std::chrono::steady_clock::now() + 75s;
  auto done = [](Session &s) { return s.world && (s.world->finished() || s.world->tick >= duration); };
  while (std::chrono::steady_clock::now() < end) {
    if (server) {
      h.update(h.world && !done(h) ? 1. / tickRate : 0.);
      check(h.online(), "host disconnected");
      if (!h.world && h.settings.slots[1].seat == Seat::Human && h.settings.slots[1].ready)
        check(h.start(), "start");
      if (h.world) {
        check(h.settings.slots[1].seat == Seat::Human, "guest dropped");
        observer.sample(h);
      }
    }
    if (client) {
      g.update(0);
      check(g.online(), g.status.c_str());
      commander.update(g);
    }
    if ((!server || done(h)) && (!client || done(g))) {
      if (server)
        observer.finish(h);
      if (client)
        commander.finish(g);
      if (!both && server)
        std::this_thread::sleep_for(150ms);
      return 0;
    }
    if ((server && !h.world) || (client && !g.world))
      std::this_thread::sleep_for(1ms);
    else if (!both && server && h.world->tick % 24 == 0)
      std::this_thread::sleep_for(1ms);
    else if (!both)
      std::this_thread::yield();
  }
  check(false, "network timed out");
}
