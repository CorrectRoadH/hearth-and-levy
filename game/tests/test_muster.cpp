#include "frontier_fixture.hpp"
#include "rts/session.hpp"
#include <chrono>
#include <cstdio>
#include <thread>

using namespace frontier_test;
using namespace std::chrono_literals;
namespace {
constexpr int opening = Community::day * 12 + 24 * tickRate;

std::vector<int> field(const Session &s) {
  const auto &t = *s.ledger();
  const auto &w = *s.world;
  check(t.harvests > 0 && t.mealsCooked > 0 && w.sides[s.local].trips > 0,
        "the opening bypassed the civilian economy");
  check(t.adults.size() > 64 && t.watch.guards && t.watch.archers && t.war.policy == WarPolicy::Consult &&
            !t.war.declarations,
        "unfunded opening or foreign war without consent");
  int home = 0, bows = 0, guards = 0;
  std::vector<int> result;
  for (const auto &r : t.adults) {
    const auto &u = w.objects[r.id];
    if (r.post.duty != Duty::Field) {
      home += military(u.kind);
      continue;
    }
    check(u.active() && u.owner == s.local && military(u.kind) && !r.unpaidSince && !u.controlled() &&
              !r.visit.active() && !r.agreement.active() && !u.load && u.order.task == Task::Guard,
          "unavailable soldier staged or not under player orders");
    bows += u.kind == Bowman;
    guards += u.kind == Guard;
    result.push_back(r.id);
  }
  check(bows && guards && home >= 3 && result.size() <= maxSelection, "no mixed army or no garrison");
  std::printf("Seat %d has %d guards and %d bows deployed, %d watch retained, %zu adults and %d trips.\n",
              s.local, guards, bows, home, t.adults.size(), w.sides[s.local].trips);
  return result;
}

struct Pair {
  Session host, guest;
  template <class Ready> void pump(Ready ready) {
    auto until = std::chrono::steady_clock::now() + (host.mustering() ? 60s : 12s);
    while (!ready()) {
      host.update(0);
      guest.update(0);
      if (!host.online() || !guest.online() || std::chrono::steady_clock::now() >= until) {
        std::fprintf(stderr, "Host %s, guest %s, mustering %d, received %u views.\n",
                     host.status.c_str(), guest.status.c_str(), int(host.mustering()), unsigned(guest.verified));
        check(false, "muster connection or timeout");
      }
      std::this_thread::yield();
    }
  }
  void run() {
    auto config = frontier(4, 913);
    config.muster = true;
    config.slots[1].seat = Seat::Open;
    config.slots[2].seat = config.slots[3].seat = Seat::Normal;
    host.settings = config;
    check(host.host(0, true) &&
              guest.join("127.0.0.1:" + std::to_string(host.port()), "Guest", Faction::Rome),
          "muster listen/join");
    pump([&] { return guest.mode == Mode::Guest; });
    check(guest.local == 1 && guest.settings.muster && guest.settings.map == Map::Frontier,
          "guest cannot see the opening");
    check(!host.startFromLobby(), "advanced a town before guest consent");
    auto profile = guest.settings.slots[1];
    profile.ready = true;
    guest.ready(profile);
    pump([&] { return host.settings.slots[1].ready; });
    check(host.startFromLobby() && host.mustering() && !host.world, "muster did not begin");
    host.update(0.);
    check(!guest.world && host.mustering(), "guest received a partial muster");
    host.cancelRestore();
    check(!host.world && !host.mustering() && host.startFromLobby(), "cancel and restart muster");
    pump([&] { return guest.verified > 0; });
    check(guest.verified == 1 && guest.world->tick == opening && host.world->tick == opening,
          "guest replayed the buildup or skipped the first view");
    auto a = field(host), b = field(guest);
    const auto &w = *host.world;
    check(guest.world->sides[1].stock == w.sides[1].stock && !guest.ledger()->find(a.front()),
          "the arriving town has the wrong books");
    for (int i : {0, 2, 3})
      check(!guest.world->sides[i].base && !guest.world->sides[i].stock[3], "foreign treasury leaked");
    int total = 0;
    for (int id : w.actors) {
      auto &u = w.objects[id];
      total += u.active() && military(u.kind);
    }
    check(total >= 120, "understaffed four-town opening");

    // Issue an ordinary formation order from each machine after deployment.
    // The guest changes its formation and orders its own watch separately.
    host.command({Verb::Formation, int(Formation::Column)});
    guest.command({Verb::Formation, int(Formation::Square)});
    guest.command({Verb::AttackMove, 0, 0, {-11.f, -6.f}, b});
    host.command({Verb::AttackMove, 0, 0, {11.f, -6.f}, a});
    int peak = 0, arrows = 0, casualties = 0;
    for (int tick = 1; tick <= 32 * tickRate; ++tick) {
      host.update(1. / tickRate);
      pump([&] { return guest.verified == unsigned(tick + 1); });
      check(!w.finished() && guest.world->tick == w.tick, "tick mismatch after opening");
      int engaged = 0;
      for (int id : w.actors) {
        const auto &u = w.objects[id];
        if (!military(u.kind) || !u.active() || !u.enemy)
          continue;
        check(w.enemy(u.owner, w.objects[u.enemy].owner), "friendly target");
        ++engaged;
      }
      for (const auto &m : w.missiles)
        arrows += !m.tower && m.start == w.tick;
      peak = std::max(peak, engaged);
    }
    for (auto &s : w.sides)
      casualties += s.slain;
    check(w.sides[0].formation == Formation::Column && w.sides[1].formation == Formation::Square &&
              guest.world->sides[1].formation == Formation::Square,
          "field order did not reach the host");
    std::printf("Muster %d soldiers, %d peak engaged, %d arrows, %d kills, %u TCP views.\n", total, peak,
                arrows, casualties, guest.verified);
    check(peak >= 30 && arrows && casualties, "troops did not engage");
  }
};
} // namespace

int main() try {
  Settings invalid;
  invalid.muster = true;
  check(!invalid.valid(), "muster accepted without Frontier");
  std::make_unique<Pair>()->run();
} catch (const std::exception &e) {
  std::fprintf(stderr, "Muster check failed: %s\n", e.what());
  return 1;
}
