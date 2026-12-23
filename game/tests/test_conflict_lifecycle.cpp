#include "frontier_fixture.hpp"
#include "rts/session.hpp"
#include "terrain.hpp"
#include <chrono>
#include <cstdio>
#include <thread>

using namespace frontier_test;
namespace {
void surrender(int seats, int ticks) {
  auto s = frontier(seats, 913);
  World w(s, Community::found);
  Community host(w);
  for (int n = 0; n < ticks; ++n)
    host.step();
  auto &loser = host.view(1);
  check(!loser.homes.empty(), "missing homes before defeat");
  // By the second council meeting the first resident can already be
  // carrying a purchase. Leave that delivery intact and take control
  // of a free resident before checking victory releases control.
  const auto &town = host.view(0);
  const auto available = [&](const Resident &r) {
    return !r.fitting && !r.visit.carrying() && !town.committed(r);
  };
  if (!available(town.adults.front()))
    check(!host.request(0, {Verb::Possess, 0, town.adults.front().id}).empty() &&
              !town.control.resident, "took control during a protected delivery");
  const auto actor = std::ranges::find_if(town.adults, available);
  check(actor != town.adults.end(), "no resident available for control");
  issue(host, 0, {Verb::Possess, 0, actor->id});
  check(town.control.resident == actor->id, "no direct control before victory");
  issue(host, 1, {Verb::Surrender});
  // When this was the last opposing team, step() does nothing. The guest
  // must still be able to decode the host's final private ledger.
  host.step();
  check(w.finished() == (seats == 2), "wrong victory state");
  check(loser.adults.empty() && loser.homes.empty() && !loser.war.active(), "defeated town still active");
  for (auto &family : loser.families)
    check(!family.house, "destroyed home remained assigned");
  if (w.finished())
    check(!host.view(0).control.resident, "direct control survived victory");
  for (int seat = 0; seat < seats; ++seat)
    Guest(s).verify(w, host.view(seat), seat);
}

void fatalShot(World &w, int player, int target) {
  const auto &u = w.objects[target];
  // Exercise the host's casualty path at contact. A volley across the
  // entire map may hit intervening buildings before reaching this actor.
  float height = battle::heightAt(u.p.x, u.p.z) + 1.f;
  // Supply enough launch power to cover structural reduction and armour.
  int force = u.hp + w.armour(u) + (u.shield() ? 4 : 0);
  if (building(u.kind) || u.kind == Kind::Ram)
    force *= 3;
  Missile shot{player, w.sides[player].base, target, w.tick, w.tick + 1, force,
               u.p + battle::Point{.1f, 0}, u.p, false};
  shot.draw = 1.f;
  shot.startHeight = shot.endHeight = height;
  w.missiles.push_back(shot);
}

void loseHome(bool finalVolley) {
  auto s = frontier(2, 913);
  World w(s, Community::found);
  Community host(w);
  auto &t = const_cast<TownView &>(host.view(0));
  auto &r = t.adults.front();
  auto &u = w.objects[r.id];
  const int home = t.families[r.family].house;
  check(w.valid(home), "missing courier home");
  int stock = t.textiles.stock[Resource::Hide];
  if (finalVolley) {
    issue(host, 0, {Verb::Allocate, int(Resource::Hide), int(Allocation::Grant), {}, {r.id, home}, false, 1});
    check(r.visit.active() && t.textiles.stock[Resource::Hide] == stock - 1, "grant not reserved");
  } else {
    // A returning resident was unloading private timber inside the house.
    r.deliverySince = w.tick;
    r.job = Job::Timber;
    r.agreement = {Pact::Personal, Delivery::Returning, t.nextTicket++, w.tick, w.tick + tickRate * 24, 3, 3};
    r.agreement.good = u.cargo = Resource::Wood;
    u.inside = home;
    u.load = 3;
    w.objects[home].sheltered.push_back(u.id);
  }
  Guest guest(s);
  guest.verify(w, t, 0);
  fatalShot(w, 1, home);
  if (finalVolley)
    fatalShot(w, 0, w.sides[1].base);
  host.step();
  check(!w.valid(home) && !t.families[r.family].house && w.finished() == finalVolley, "home not lost");
  if (finalVolley)
    check(!r.visit.active() && t.textiles.stock[Resource::Hide] == stock && !r.possessions[Resource::Hide],
          "invalid errand failed to refund the grant");
  else
    check(!u.inside && r.deliverySince < 0 && r.agreement.personal() && u.load == 3 &&
              u.order.task == Task::Deposit && w.valid(u.order.target),
          "eviction lost the delivery or left the courier indoors");
  guest.verify(w, t, 0);
  Guest(s).verify(w, host.view(1), 1);
}

void staffed(World &w) {
  Community::found(w);
  for (int i = 0; i < 3; ++i) {
    int id = w.spawn(Guard, 1, {10.f + i, 0});
    auto &u = w.objects[id];
    while (!jobAllowed(Job::Watch, u.appearance))
      ++u.appearance;
    for (auto &item : u.outfit.worn)
      item.fit = battle::people::bodyFor(u.appearance);
  }
}

void invalidCouncil(const World &w, const TownView &valid) {
  auto reject = [&](auto alter) {
    auto t = valid;
    alter(t.war);
    World guest(w.config, [](World &copy) { copy.managed = true; });
    TownView ledger;
    auto packet = snapshot(w, t, 1);
    try {
      wire::Reader reader(packet.data);
      receiveView(reader, guest, ledger, 1);
    } catch (const wire::Error &) {
      return;
    }
    check(false, "inconsistent council accepted");
  };
  for (int seat : {1, 3}) {
    reject([&](WarCouncil &c) { c.rival = seat; });
    reject([&](WarCouncil &c) { c.incoming[seat] = {Resource::Wood, w.tick, 6}; });
  }
  // Zero announces an attack on the town itself. It is no offer of terms.
  reject([&](WarCouncil &c) { c.incoming[0] = {Resource::Wood, w.tick, WarCouncil::termsLimit + 1}; });
  reject([](WarCouncil &c) { c.pledged = 1; });
  reject([](WarCouncil &c) { c.minimum = 4; });
  reject([](WarCouncil &c) { c.away = 2; });
  reject([](WarCouncil &c) {
    c.stage = WarStage::Return;
    c.carried = 1;
  });
  reject([](WarCouncil &c) {
    c.stage = WarStage::Peace;
    c.approved = true;
  });
  reject([](WarCouncil &c) { c.objective = {-76, 76}; });
}

// Start with a known field party. Economics and the journey to the target
// are covered by campaign and Frontier tests. Here we sample *between*
// council meetings, when control, casualties or a network exit can intervene.
std::vector<int> marchingParty(World &w, Community &host) {
  host.step();
  auto &t = const_cast<TownView &>(host.view(1));
  std::vector<int> ids;
  for (auto &r : t.adults) {
    if (w.objects[r.id].kind != Guard)
      continue;
    r.job = Job::Watch;
    r.nextPay = Community::day / 4;
    r.post = {Duty::Expedition};
    ids.push_back(r.id);
  }
  check(ids.size() == 3, "field party missing");
  auto &c = t.war;
  c.policy = WarPolicy::Delegate;
  c.stage = WarStage::March;
  c.sent = c.away = 3;
  c.rival = 0;
  c.observed = 0;
  c.reason = Resource::Wood;
  c.site = Town;
  c.objective = w.sides[0].capital;
  c.serial = c.since = w.tick;
  c.until = w.tick + Community::day;
  c.declarations = 1;
  auto &tiles = w.sight[1].tiles;
  tiles[Vision::cell(c.objective)] = 1;
  tiles[Vision::cell({-76, 76})] = 0;
  return ids;
}

void handover() {
  auto s = frontier(4, 913);
  World w(s, staffed);
  Community host(w);
  auto ids = marchingParty(w, host);
  auto &t = const_cast<TownView &>(host.view(1));
  auto &c = t.war;
  Guest mirror(s);
  mirror.verify(w, t, 1);
  invalidCouncil(w, t);
  check(!host.request(0, {Verb::Hold, 0, 0, {}, {ids[0]}}).empty(), "foreign control");
  for (int n = 0; n < 2; ++n) {
    issue(host, 1, {Verb::Hold, 0, 0, {}, {ids[0]}});
    check(c.away == 2 && c.sent == 3, "double withdrawal");
  }
  issue(host, 1, {Verb::Possess, 0, ids[1]});
  check(c.away == 1 && c.sent == 3, "controlled soldier counted twice");
  mirror.verify(w, t, 1);
  host.disconnect(1);
  check(!t.control.resident && t.find(ids[0])->post.duty == Duty::None &&
            t.find(ids[2])->post.duty == Duty::Expedition && c.away == 1,
        "disconnect stranded watch");
  c.stage = WarStage::Return;
  c.outcome = WarOutcome::Captured;
  c.carried = t.find(ids[2])->post.spoils = 4;
  mirror.verify(w, t, 1);
  fatalShot(w, 0, ids[2]);
  host.step();
  check(!w.valid(ids[2]) && !c.away && !c.carried && !c.delivered, "lost supplies remained in transit");
  mirror.verify(w, t, 1);
  issue(host, 1, {Verb::Surrender});
  check(!c.active() && !c.away && !c.carried, "defeated party did not stand down");
  mirror.verify(w, t, 1);
}

// Signed terms release unnecessary troops under safe passage. If either
// town falls before pickup, the reserved goods must be refunded once.
void termsHandover(int defeated) {
  auto s = frontier(4, 913);
  World w(s, staffed);
  Community host(w);
  auto ids = marchingParty(w, host);
  auto &defender = const_cast<TownView &>(host.view(0));
  const auto &war = host.view(1).war;
  const auto &stock = w.sides[0].stock[1];
  const int initial = stock;
  defender.war.incoming[1] = {Resource::Wood, w.tick, 9};
  Command order{Verb::War, int(WarOrder::Settle), 1};
  order.serial = w.tick;
  issue(host, 0, order);
  check(war.stage == WarStage::Collect && war.pledged == 9 && war.away == 2 && stock == initial - 9,
        "payment or envoy assignment incorrect");
  host.disconnect(1);
  const auto &withdrawn = w.objects[ids[2]];
  check(withdrawn.order.passage == 0 && withdrawn.order.task == Task::Move,
        "departure cancelled protected retreat");
  fatalShot(w, 0, ids[0]);
  host.step();
  check(war.pledged == 9 && war.away == 1, "envoy casualty ignored");
  for (int seat = 0; seat < 4; ++seat)
    Guest(s).verify(w, host.view(seat), seat);
  issue(host, defeated, {Verb::Surrender});
  check(!war.pledged && stock == initial, "defeat failed to refund reserved goods");
  host.step();
  check(stock == initial, "double refund after defeat");
  for (int seat = 0; seat < 4; ++seat)
    Guest(s).verify(w, host.view(seat), seat);
}

// Only losing a connected peer transfers a town. A timed-out introduction,
// missing first-person input, or a paused game must never surrender the seat.
void networkExit() {
  using namespace std::chrono_literals;
  Session host, guest;
  check(host.host(0, true), "lifecycle loopback listen");
  host.settings.slots[1].seat = Seat::Open;
  auto address = "127.0.0.1:" + std::to_string(host.port());
  auto until = [&](auto ready, double advance = 0.) {
    auto deadline = std::chrono::steady_clock::now() + 8s;
    while (!ready()) {
      check(std::chrono::steady_clock::now() < deadline, "lifecycle loopback deadline");
      host.update(advance);
      guest.update(0);
      std::this_thread::sleep_for(1ms);
    }
  };
  Transport silent;
  check(silent.dial(address), "lifecycle silent client");
  until([&] {
    for (const auto &event : silent.poll())
      if (event.status == Transport::Status::Closed)
        return true;
    return false;
  }, 9.);
  check(host.settings.slots[1].seat == Seat::Open, "timed-out introduction occupied a seat");
  auto join = [&] { check(guest.join(address, "Visitor", Faction::Greek), "lifecycle join"); };
  join();
  until([&] { return guest.mode == Mode::Guest; });
  auto profile = guest.settings.slots[guest.local];
  profile.ready = true;
  guest.ready(profile);
  until([&] { return host.settings.slots[1].ready; });
  check(host.start(), "lifecycle start");
  until([&] { return guest.ledger(); });
  const int resident = guest.ledger()->adults.front().id;
  guest.command({Verb::Possess, 0, resident});
  until([&] { return guest.ledger() && guest.ledger()->control.resident == resident; }, 1. / tickRate);
  until([&] { return guest.ledger() && !guest.ledger()->control.resident; }, 1. / tickRate);
  host.pause(true);
  host.update(10.);
  guest.update(10.);
  const auto &slot = host.world->config.slots[1];
  check(guest.online() && slot.seat == Seat::Human, "idle control replaced a human");
  guest.leave();
  until([&] { return host.settings.slots[1].seat == Seat::Open; });
  host.pause(false);
  host.update(1. / tickRate);
  check(slot.seat == Seat::Normal && !host.world->sides[1].automated &&
            slot.name == profile.name && slot.team == profile.team && slot.faction == profile.faction,
        "disconnected town changed identity or used skirmish AI");
  join();
  until([&] { return guest.mode == Mode::Local; });
  check(slot.seat == Seat::Normal, "late connection took over a running town");
  host.lobby();
  join();
  until([&] { return guest.mode == Mode::Guest; });
  check(guest.local == 1, "returning to the lobby stranded a seat");
}
} // namespace
int main() try {
  surrender(2, 0);
  surrender(2, 101);
  surrender(4, 101);
  loseHome(false);
  loseHome(true);
  handover();
  termsHandover(0);
  termsHandover(1);
  networkExit();
  std::puts("Final ledgers, field orders, disconnects, treaty handovers and casualty checks passed.");
} catch (const std::exception &e) {
  std::fprintf(stderr, "%s\n", e.what());
  return 1;
}
