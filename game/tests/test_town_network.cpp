#include "rts/session.hpp"
#include "town/view.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace battle::rts;
using namespace std::chrono_literals;
namespace {
void check(bool ok, const char *why) {
  if (ok)
    return;
  std::fprintf(stderr, "Town multiplayer test failed: %s\n", why);
  std::exit(1);
}
void process(bool host, int port) {
  Session s;
  if (host) {
    check(s.host(port, true), "listen");
    s.settings.slots[1].seat = Seat::Open;
    std::printf("LISTENING %d\n", s.port());
    std::fflush(stdout);
  } else
    check(s.join("127.0.0.1:" + std::to_string(port), "Guest", Faction::Rome), "join");
  bool requested = false, ready = false;
  auto until = std::chrono::steady_clock::now() + 20s;
  while (std::chrono::steady_clock::now() < until) {
    s.update(host && s.world && s.world->tick < 600 ? .05 : 0.);
    check(s.online(), "lost connection");
    if (host && !s.world && s.settings.slots[1].seat == Seat::Human && s.settings.slots[1].ready)
      check(s.start(), "town start");
    if (!host && !ready && s.mode == Mode::Guest) {
      auto profile = s.settings.slots[s.local];
      profile.ready = true;
      s.ready(profile);
      ready = true;
    }
    if (s.ledger() && !s.ledger()->adults.empty()) {
      if (!requested) {
        s.command({Verb::Pledge, int(Job::Ore), host ? 2 : 4});
        s.command({Verb::Train, int(Kind::Worker), 0, {}, {s.world->sides[s.local].base}});
        requested = true;
      }
      if (s.world->tick == 600) {
        check(s.ledger()->bonus[int(Job::Ore)] == (host ? 2 : 4), "private bonus");
        check(s.ledger()->adults.size() == 8 && s.world->sides[s.local].trained == 0, "spawn bypass");
        check(s.world->count(s.local, Kind::Town) == 1, "construction");
        if (!host) {
          check(s.verified == 601, "missing snapshots");
          check(!s.world->sides[0].base && !s.world->count(0, Kind::Worker), "leaked rival");
        }
        std::printf("tick %d slot %d, %u received snapshots, %zu households, %zu adults\n", s.world->tick,
                    s.local, s.verified, s.ledger()->families.size(), s.ledger()->adults.size());
        if (host)
          std::this_thread::sleep_for(180ms);
        return;
      }
    }
    std::this_thread::sleep_for(2ms);
  }
  check(false, "timeout");
}
} // namespace
int main(int argc, char **argv) {
  if (argc > 2) {
    process(std::string_view(argv[1]) == "host", std::atoi(argv[2]));
    return 0;
  }
  Session host, guest;
  check(host.host(0, true), "listen");
  host.settings.slots[1].seat = Seat::Open;
  check(guest.join("127.0.0.1:" + std::to_string(host.port()), "Guest", Faction::Greek), "guest");
  auto pump = [&](int n) {
    while (n--) {
      host.update(0);
      guest.update(0);
      std::this_thread::sleep_for(1ms);
    }
  };
  pump(60);
  check(guest.mode == Mode::Guest, "lobby");
  auto me = guest.settings.slots[guest.local];
  me.ready = true;
  guest.ready(me);
  pump(45);
  check(host.start(), "ready");
  pump(65);
  check(guest.ledger() && guest.ledger()->adults.size() == 8, "initial view");
  int home = host.world->sides[0].base;
  check(!guest.world->valid(home), "unseen building");
  guest.update(120);
  check(guest.world->tick == 0, "guest advanced time");
  guest.command({Verb::Pledge, int(Job::Food), 5});
  guest.command({Verb::Assign, int(Job::Watch), 0, {}, {host.ledger()->adults[0].id}});
  pump(30);
  host.update(.1);
  pump(50);
  check(guest.world->tick == host.world->tick, "tick mismatch");
  check(!host.ledger()->bonus[int(Job::Food)] && guest.ledger()->bonus[int(Job::Food)] == 5,
        "cross-player write");
  check(host.ledger()->adults[0].choice == Job::Auto, "stolen resident");
  check(guest.status == "Choose your own residents.", "missing rejection");
  host.pause(true);
  pump(20);
  host.update(4);
  guest.update(4);
  check(guest.world->tick == 2 && host.world->tick == 2, "pause");
  host.lobby();
  pump(20);
  check(!host.ledger() && !guest.ledger(), "stale town view");
}
