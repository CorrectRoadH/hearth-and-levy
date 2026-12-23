#include "parting.hpp"
#include "rts/session.hpp"
#include "terrain.hpp"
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
      s.command({Verb::Reserve, int(Resource::Sword), 3});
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
      if (!r.agreement.training() || !u.inside)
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
// The attacking client knows its private ledger and only the public
// objects in sight. Give a trained archer ordinary mouse/button orders.
// The guest never chooses a victim or sends a damage value.
struct GuestArcher {
  int id = 0, requested = 0, first = -1, releases = 0, last = -1;
  battle::Point aimPoint{};
  float aimHeight = 0;
  int landmark = 0, lastRelease = -1;
  // Aim at solid material the guest can actually see. In particular the
  // centre of an open gate is empty, and its leaves swing under alarm.
  bool sight(const World &w, const Object &archer, const Object &b) {
    if (!b.alive() || b.owner != 0 || !b.complete() || b.lowTarget() || !w.visible(archer.owner, b))
      return false;
    const auto front = drive::forward(b.angle);
    const auto across = right(front);
    auto point = b.p;
    if (b.kind == Gate) {
      const float side = dot(archer.p - b.p, across) < 0 ? -1.f : 1.f;
      const auto axis = across * (-side * std::cos(b.gateAngle())) - front * std::sin(b.gateAngle());
      point = b.p + across * (side * Object::hinge) + axis * .45f;
    } else if (!fortification(b.kind)) {
      point = b.p + (archer.p - b.p).unit() * (b.radius() * .8f);
    }
    if (w.sight[archer.owner].at(point) != 2 || distance(archer.p, point) > w.range(archer))
      return false;
    aimPoint = point;
    aimHeight = battle::heightAt(point.x, point.z) + (b.hasCover() ? b.coverHeight() * .55f : 1.45f);
    return true;
  }
  bool sawFlight = false, spent = false, landed = false, returned = false;
  void update(Session &s, const std::vector<int> &force) {
    if (!s.world || !s.ledger() || force.empty() || returned || s.world->tick == last)
      return;
    const auto &w = *s.world;
    const auto &control = s.ledger()->control;
    last = w.tick;
    if (!id) {
      for (int i : force) {
        if (!w.valid(i) || w.objects[i].kind != Bowman)
          continue;
        const auto &archer = w.objects[i];
        for (int k : w.structures) {
          const auto &b = w.objects[k];
          if (!sight(w, archer, b))
            continue;
          id = i;
          landmark = k;
          requested = last;
          s.command({Verb::Possess, 0, id});
          return;
        }
      }
      return;
    }
    if (!control.resident) {
      if (landed) {
        check(w.valid(id) && !w.objects[id].controlled(), "release did not restore the archer");
        returned = true;
        s.command({Verb::AttackMove, 0, 0, aimPoint, {id}});
        return;
      }
      check(last - requested < 60, "takeover lost or denied");
      return;
    }
    check(control.resident == id, "takeover selected another resident");
    if (first < 0)
      first = last;
    const auto &u = w.objects[id];
    for (auto &a : w.missiles)
      if (a.from == id && a.draw > .99f) {
        check(!a.target && !a.damage, "host leaked a target or damage");
        sawFlight = true;
      }
    spent |= control.stamina < drive::full;
    if (control.result == Result::Hit || control.result == Result::Kill) {
      if (!landed) {
        std::printf("Guest archer %d scored at tick %d after %d releases, stamina %d.\n", id, last,
                    releases, control.stamina);
        landed = true;
        s.command({Verb::Relinquish, 0, id});
      }
      return;
    }
    check(last - first < 220, "free-aim arrows failed to connect");
    // Refresh only from a current guest observation. A lost landmark
    // leaves the last visible point, never an unseen target or hit result.
    if (w.valid(landmark))
      sight(w, u, w.objects[landmark]);
    auto to = aimPoint - u.p;
    const float range = distance(aimPoint, u.p);
    const float rise = aimHeight - (battle::heightAt(u.p.x, u.p.z) + eyeHeight(u) - .065f);
    const float pitch = std::atan2(rise + Missile::arc(range / 30.f), range);
    battle::Point aim{std::atan2(to.x, to.z), pitch};
    // Break contact with a friendly troop if the first shot hits cover.
    int keys = 0;
    if (last - first < 5)
      keys = drive::Forward | drive::Sprint;
    else if (u.stance == Stance::WindUp) {
      if (last - u.stanceSince < drive::drawTicks)
        keys = drive::Attack;
      else if (lastRelease != u.stanceSince) {
        lastRelease = u.stanceSince;
        ++releases;
      }
    } else if (u.stance == Stance::Ready)
      keys = drive::Attack;
    else if (releases)
      keys = drive::Right;
    s.command({Verb::Direct, keys, id, aim});
  }
  void finish() const { check(sawFlight && landed && spent && returned, "incomplete direct raid"); }
};
struct Observer {
  int directArcher = 0, controlledTicks = 0, directFlights = 0;
  bool handedBack = false;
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
    check(!t.control.resident, "guest took host control");
    if (directArcher && w.valid(directArcher) && !w.objects[directArcher].controlled())
      handedBack = true;
    for (auto id : w.actors) {
      auto &u = w.objects[id];
      if (u.owner != 1 || !u.alive())
        continue;
      if (u.controlled()) {
        check(u.kind == Bowman && (!directArcher || directArcher == id),
              "wrong resident under guest control");
        directArcher = id;
        ++controlledTicks;
      }
      if (military(u.kind) && w.visible(0, u) && firstSight < 0)
        firstSight = w.tick;
    }
    for (auto &arrow : w.missiles)
      if (arrow.start == w.tick) {
        if (arrow.owner == 1 && arrow.draw > .99f) {
          check(arrow.from == directArcher && !arrow.target, "direct shot used an automatic target");
          ++directFlights;
        }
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
        if (item.good != Resource::Sword)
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
      alarm = std::max(alarm, t.market.wanted[Resource::Sword]);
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
  const bool direct = argc > 1 && std::string_view(argv[1]) == "--direct";
  if (direct) {
    --argc;
    ++argv;
  }
  check(argc == 1 ||
            (argc == 3 && (std::string_view(argv[1]) == "host" || std::string_view(argv[1]) == "guest")),
        "usage: test_raid [--direct] [host 0 | guest PORT]");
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
  GuestArcher pilot;
  auto end = std::chrono::steady_clock::now() + 75s;
  auto done = [](Session &s) { return s.world && (s.world->finished() || s.world->tick >= duration); };
  while (std::chrono::steady_clock::now() < end) {
    if (server) {
      h.update(h.world && !done(h) && !h.crowded() ? 1. / tickRate : 0.);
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
      if (direct)
        pilot.update(g, commander.force);
    }
    if ((!server || done(h)) && (!client || done(g))) {
      if (server)
        observer.finish(h);
      if (client)
        commander.finish(g);
      if (direct && server) {
        std::printf("Host direct control %d ticks, aimed flights %d, returned %d.\n",
                    observer.controlledTicks, observer.directFlights, int(observer.handedBack));
        check(observer.directFlights && observer.handedBack && observer.controlledTicks >= drive::drawTicks,
              "missing host control, shot or return");
      }
      if (direct && client)
        pilot.finish();
      if (!both && server)
        outlastGuest(h);
      return 0;
    }
    if ((server && !h.world) || (client && !g.world))
      std::this_thread::sleep_for(1ms);
    else if (!both && server && direct && observer.firstSight >= 0 && !observer.handedBack &&
             h.world->tick - observer.firstSight < 460)
      std::this_thread::sleep_for(10ms);
    else if (!both && server && h.world->tick % 24 == 0)
      std::this_thread::sleep_for(1ms);
    else if (!both)
      std::this_thread::yield();
  }
  check(false, "network timed out");
}
