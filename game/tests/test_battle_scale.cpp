#include "town_fixture.hpp"
#include "rts/transport.hpp"
#include <chrono>
#include <thread>
#include <memory>

using namespace town_test;
namespace {
using Clock = std::chrono::steady_clock;

Settings setup() {
  Settings s;
  s.limit = 200;
  for (int i = 0; i < players; ++i) {
    s.slots[i].seat = Seat::Human;
    s.slots[i].team = i % 2;
  }
  return s;
}

// Deliberately start at the population ceiling. This isolates combat and
// publication cost from the many generations needed to grow four towns.
void battlefield(World &w) {
  w.managed = true;
  for (int i = 0; i < players; ++i) {
    const float flank = i < 2 ? -12.f : 12.f;
    const float sign = i % 2 ? 1.f : -1.f;
    auto &side = w.sides[i];
    side.capital = {sign * 48.f, flank};
    side.base = w.spawn(Town, i, side.capital);
    side.stock = {1000, 0, 0, 1000};
    for (int j = 0; j < w.config.limit; ++j) {
      Point pos{sign * (19.f + j / 20 * 1.08f), flank + (j % 20 - 9.5f) * 1.08f};
      auto &u = w.objects[w.spawn(j < 140 ? Guard : Bowman, i, pos)];
      while (!jobAllowed(Job::Archer, u.appearance))
        u.appearance = battle::hash(u.appearance + 0x9e3779b9u);
    }
  }
  for (float z : {-12.f, 12.f})
    w.spawn(Crag, -1, {-5.f, z});
}

void deploy(World &w, Community &host, int i) {
  auto &t = const_cast<TownView &>(host.view(i));
  const auto &side = w.sides[i];
  check(side.population == w.config.limit && int(t.adults.size()) == maxSelection, "population ceiling");
  // The defenders stand their ground. Their opponents form two lines on
  // the march, path around the crags and acquire targets through fog.
  Command order{i % 2 ? Verb::Hold : Verb::AttackMove};
  order.p = {26.f, side.capital.z};
  for (auto &r : t.adults) {
    r.job = w.objects[r.id].kind == Guard ? Job::Watch : Job::Archer;
    r.nextPay = 3 * tickRate;
    order.ids.push_back(r.id);
  }
  wire::Writer packet(wire::Message::Order);
  packet.command(order);
  wire::Reader input(packet.data);
  auto decoded = input.command();
  input.finish();
  check(decoded.ids == order.ids && host.request(i, decoded).empty(), "full regiment order");
}

// Count close pairs outside the host timings. A dangling shield strap can
// overlap a neighbour, but two bodies should never fight from the same spot.
struct Separation {
  Neighbours sample;
  int fighters = 0, crushed = 0, overlap = 0, shields = 0, opposing = 0, jerks = 0, slips = 0, anchored = 0;
  float closest = 100, maxStep = 0;
  void observe(const World &w) {
    sample.reset(w.objects.size());
    for (int id : w.actors) {
      auto &u = w.objects[id];
      if (!u.active() || !military(u.kind))
        continue;
      if (u.enemy) {
        ++fighters;
        if (u.swing >= 0) {
          ++anchored;
          slips += distance(u.p, u.prev) > .04f;
        }
        maxStep = std::max(maxStep, distance(u.p, u.prev));
        jerks += distance(u.p, u.prev) > .36f;
      }
      sample.around(u.p, 1.3f, [&](int other) {
        auto &v = w.objects[other];
        if (!u.enemy && !v.enemy)
          return;
        float d = distance(u.p, v.p);
        closest = std::min(closest, d);
        crushed += d < .6f;
        overlap += d < u.radius() + v.radius();
        shields += d < .9f;
        opposing += w.enemy(u.owner, v.owner) && d < 1.05f;
      });
      sample.add(id, u.p, u.radius());
    }
  }
  void report() const {
    check(fighters > 15000 && anchored > 10000, "battle did not close");
    check(crushed * 1000 < fighters && overlap * 100 < fighters && opposing * 100 < fighters,
          "soldiers fighting through each other");
    check(slips * 100 < anchored, "feet sliding during strikes");
    std::printf("Striking %d samples %d foot slips\n", anchored, slips);
    std::printf("Spacing %d engaged samples  %d tight  %d overlap  %d shields  %d enemy  min %.3f  max "
                "step %.3f  %d jerks\n",
                fighters, crushed, overlap, shields, opposing, closest, maxStep, jerks);
  }
};

struct Observer {
  World guest{setup(), [](World &w) { w.managed = true; }};
  TownView ledger;
  wire::Bytes pending;
  int peakFrames = 0, peakOpponents = 0, peakArrows = 0;
  size_t peakBytes = 0;
  int frames = 0, snapshots = 0;
  void consume(const wire::Bytes &frame, int player) {
    ++frames;
    check(frame.size() <= wire::frameLimit, "transport frame overflow");
    wire::Reader r(frame);
    if (receiveViewFrame(r, pending, guest, ledger, player))
      ++snapshots;
    check(guest.tick == snapshots, "missing, duplicate or partial tick");
  }
  void verify(const World &w, const TownView &t, int player, const wire::Bytes &view) {
    check(pending.empty() && guest.tick == w.tick, "incomplete snapshot");
    check(ledger.adults == t.adults && ledger.families == t.families,
          "private households or soldiers changed");
    check(guest.sides[player].stock == w.sides[player].stock &&
              guest.sight[player].tiles == w.sight[player].tiles,
          "stock or fog changed");
    check(ledger.war == t.war, "war council changed in transit");
    int seen = 0;
    for (int id : w.actors) {
      auto &u = w.objects[id];
      if (!u.alive())
        continue;
      bool visible = u.owner == player || (!u.inside && w.sight[player].at(u.p) == 2);
      check(guest.valid(id) == visible, "fog leaked or hid a visible actor");
      if (!visible)
        continue;
      const auto &other = guest.objects[id];
      check(other.hp == u.hp && other.p == u.p && other.kind == u.kind, "replicated troop");
      if (w.enemy(player, u.owner))
        ++seen;
    }
    if (w.tick == 1)
      check(!seen, "enemies visible before contact");
    peakFrames = std::max(peakFrames, frames);
    frames = 0;
    peakBytes = std::max(peakBytes, view.size());
    peakOpponents = std::max(peakOpponents, seen);
    peakArrows = std::max(peakArrows, int(guest.missiles.size()));
  }
};

// Each client gets exactly one ordinary transport poll before the test
// drains delayed TCP bytes. Report the ratio without a machine-speed cutoff.
struct Loopback {
  Transport server;
  std::array<Transport, players> sockets;
  std::array<int, players> peers{};
  int arrived = 0, sent = 0;
  Loopback() {
    check(server.listen(0, true), "listen on loopback");
    for (int i = 1; i < players; ++i) {
      peers[i] = -1;
      check(sockets[i].dial("127.0.0.1:" + std::to_string(server.port())), "dial");
      bool ready = false;
      auto deadline = Clock::now() + std::chrono::seconds(5);
      while (peers[i] < 0 || !ready) {
        check(Clock::now() < deadline, "handshake timeout");
        for (auto &event : server.poll()) {
          check(event.status == Transport::Status::Connected, "unexpected server event");
          peers[i] = event.peer;
        }
        for (auto &event : sockets[i].poll()) {
          check(event.status == Transport::Status::Connected, "unexpected client event");
          ready = true;
        }
        std::this_thread::yield();
      }
    }
  }
  void deliver(const std::array<wire::Bytes, players> &views, Observer *clients, int tick) {
    for (int i = 1; i < players; ++i)
      sendView(views[i], [&](const wire::Bytes &frame) { server.send(peers[i], frame); });
    auto deadline = Clock::now() + std::chrono::seconds(5);
    for (int i = 1; i < players; ++i) {
      ++sent;
      bool first = true;
      while (clients[i].guest.tick < tick) {
        check(Clock::now() < deadline, "loopback timeout");
        for (auto &event : sockets[i].poll()) {
          check(event.status == Transport::Status::Data, "guest disconnected");
          clients[i].consume(event.data, i);
        }
        if (clients[i].guest.tick < tick) {
          first = false;
          check(server.poll().empty(), "host disconnected");
          std::this_thread::yield();
        }
      }
      arrived += first;
    }
  }
};

// Once the first soldier proves that no path crosses a wall, the rest
// of the formation must not repeat a full A* flood on the same revision.
void blockedColumn() {
  Navigation nav;
  auto barrier = [&](bool breach) {
    nav.rebuild();
    for (float z = 1.f-edge; z < edge; z += 1.5f)
      if (!breach || std::abs(z) > 3.f)
        nav.obstacle({0, z}, 1.05f);
  };
  barrier(false);
  Route route;
  check(!nav.find({-20, 20}, {20, 20}, route), "walked through a sealed wall");
  auto first = nav.visits;
  for (int i = 1; i < 400; ++i)
    check(!nav.find({-20.f - i / 20, i % 20 - 9.5f}, {20.f + i / 20, i % 20 - 9.5f}, route), "wall bypass");
  check(first > 0 && nav.visits == first, "repeated unreachable route searches");
  barrier(true);
  check(nav.find({-20, 20}, {20, 20}, route) && route.corners.size() > 1, "stale route after breach");
}

struct Timing {
  std::vector<double> ms;
  double total = 0;
  void record(Clock::time_point begin, Clock::time_point end) {
    ms.push_back(std::chrono::duration<double, std::milli>(end - begin).count());
    total += ms.back();
  }
  void print(const char *label) {
    std::ranges::sort(ms);
    std::printf("%s mean %.3f ms  p95 %.3f ms  max %.3f ms\n", label, total / ms.size(),
                ms[ms.size() * 95 / 100], ms.back());
  }
};
} // namespace

int main(int argc, char **argv) {
  blockedColumn();
  std::unique_ptr<Loopback> network;
  if (argc == 2 && std::string_view(argv[1]) == "--loopback")
    network = std::make_unique<Loopback>();
  World w(setup(), battlefield);
  Community host(w);
  auto observers = std::make_unique<Observer[]>(players);
  for (int i = 0; i < players; ++i)
    deploy(w, host, i);
  Timing simulation, encoding;
  Separation spacing;
  int engaged = 0;
  for (int tick = 1; tick <= tickRate * 26; ++tick) {
    auto begin = Clock::now();
    host.step();
    auto step = Clock::now();
    std::array<wire::Bytes, players> views;
    for (int i = 1; i < players; ++i)
      views[i] = snapshot(w, host.view(i), i).data;
    auto end = Clock::now();
    simulation.record(begin, step);
    encoding.record(step, end);
    check(w.tick == tick, "match ended prematurely");
    if (network)
      network->deliver(views, observers.get(), tick);
    for (int i = 1; i < players; ++i) {
      if (!network)
        sendView(views[i], [&](const wire::Bytes &frame) { observers[i].consume(frame, i); });
      observers[i].verify(w, host.view(i), i, views[i]);
    }
    if (tick % 3 == 0)
      spacing.observe(w);
    int fighting = 0;
    for (int id : w.actors)
      fighting += w.objects[id].active() && w.objects[id].enemy != 0;
    engaged = std::max(engaged, fighting);
  }
  spacing.report();
  int casualties = 0;
  for (int i = 0; i < players; ++i) {
    auto &side = w.sides[i];
    check(side.stock[3] == 1000 - 2 * w.config.limit, "watch wages");
    check(int(host.view(i).adults.size()) == side.population, "lost soldier still on payroll");
    casualties += w.config.limit - side.population;
    if (!i)
      continue;
    const auto &o = observers[i];
    check(o.peakFrames > 1 && o.peakBytes <= viewLimit, "fragment coverage");
    check(o.peakOpponents > 50 && o.peakArrows > 0, "battle missing from guest view");
    std::printf("Guest %d  peak %zu of %zu bytes  %d frames  %d opponents  %d arrows\n", i, o.peakBytes,
                viewLimit, o.peakFrames, o.peakOpponents, o.peakArrows);
  }
  check(engaged > 200 && casualties > 50 && w.nav.visits, "mass combat or pathfinding missing");
  std::printf("Host %d troops  %d peak engaged  %d casualties  %llu path searches  %llu visits\n",
              players * w.config.limit, engaged, casualties, (unsigned long long)w.nav.searches, (unsigned long long)w.nav.visits);
  if (network)
    std::printf("Loopback %d of %d snapshots complete in first poll\n", network->arrived, network->sent);
  simulation.print("Simulation");
  encoding.print("Encoding three views");
}
