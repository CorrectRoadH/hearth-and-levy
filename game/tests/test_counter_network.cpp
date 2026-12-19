#include "town_fixture.hpp"
#include "rts/session.hpp"
#include "town/handwork.hpp"
#include <chrono>
#include <thread>

using namespace battle;
using namespace battle::rts;
using namespace town_test;
using namespace std::chrono_literals;

namespace {
// Only construction of the tiny test district and the initial standing
// position use host access. All decisions, orders, movement and assertion
// data come from the joining player's own snapshots.
struct District {
  Session host, guest;
  int resident = 0, market = 0, post = 0, depot = 0, tower = 0, tailor = 0;
  float yaw = 0;
  void pump() {
    guest.update(0);
    host.update(0);
    if (!guest.online() || !host.online()) {
      std::fprintf(stderr, "Host %s, guest %s\n", host.status.c_str(), guest.status.c_str());
      check(false, "connection dropped");
    }
  }
  template <class Done> void until(Done done) {
    auto end = std::chrono::steady_clock::now() + 20s;
    while (!done()) {
      pump();
      check(std::chrono::steady_clock::now() < end, "loopback timed out");
      std::this_thread::yield();
    }
  }
  District() {
    check(host.host(0, true), "listen on loopback");
    host.settings.slots[1].seat = Seat::Open;
    check(guest.join("127.0.0.1:" + std::to_string(host.port()), "Carrier", Faction::Medieval),
          "connect guest");
    until([&] { return guest.mode == Mode::Guest; });
    auto seat = guest.settings.slots[guest.local];
    seat.ready = true;
    guest.ready(seat);
    until([&] { return host.settings.slots[1].seat == Seat::Human && host.settings.slots[1].ready; });
    check(host.start(), "start server settlement");
    until([&] { return guest.verified > 0; });
    auto &w = *host.world;
    resident = view().adults.front().id;
    const auto &actor = w.objects[resident];
    check(actor.owner == guest.local && guest.local == 1, "guest worker");
    const Point point{194, 185};
    market = w.spawn(Market, guest.local, point);
    post = w.spawn(Post, -1, point + Point{0, -15});
    depot = w.spawn(Depot, guest.local, point + Point{10, -10});
    tower = w.spawn(Tower, guest.local, point + Point{11, -1});
    tailor = w.spawn(Tailor, guest.local, point + Point{1, 9});
    w.spawn(House, guest.local, point + Point{-9, 6});
    auto &u = w.objects[resident];
    u.p = u.prev = u.anchor = point + Point{0, -w.objects[market].radius() - .8f};
    u.angle = u.lastAngle = 0;
    w.rebuild();
    guest.command({Verb::TradePolicy, 0});
    guest.command({Verb::Reserve, int(Resource::Wood), 40});
    guest.command({Verb::Possess, 0, resident});
    advance();
    advance();
    check(view().control.resident == resident && view().counter.site == market, "private market counter");
    check(!host.ledger()->counter.site && !host.ledger()->find(resident), "guest order or account leaked");
  }
  const TownView &view() const { return *guest.ledger(); }
  const Resident &person() const { return *view().find(resident); }
  const Object &actor() const { return guest.world->objects[resident]; }
  const Realm &side() const { return guest.world->sides[guest.local]; }
  void advance(int keys = 0) {
    guest.command({Verb::Direct, keys, resident, {yaw, -.09f}});
    pump();
    const auto old = guest.verified;
    host.update(1. / tickRate);
    until([&] { return guest.verified != old; });
    check(guest.verified == unsigned(guest.world->tick) + 1, "snapshot skipped");
  }
  void face(int id) {
    const auto &w = *guest.world;
    const auto destination = w.valid(id) ? w.objects[id].p : actor().order.p;
    for (int tick = 0; tick < 25 * tickRate; ++tick) {
      const auto diff = destination - actor().p;
      yaw = std::atan2(diff.x, diff.z);
      if (interaction(w, actor(), yaw, -.09f) == id) {
        advance();
        if (interaction(w, actor(), yaw, -.09f) == id)
          return;
      }
      advance(drive::Forward);
    }
    std::fprintf(stderr, "Wanted %d, at %.2f %.2f, site %.2f %.2f\n", id, actor().p.x, actor().p.z,
                 destination.x, destination.z);
    check(false, "guest walk did not reach the site");
  }
  void trip() {
    const auto good = Resource::Wool;
    const auto line = view().counter.lines[int(good)];
    check(line.buy && line.buyPrice, "host quoted an import");
    const auto order =
        counterOrder(view(), person(), market, CounterAction::Import, int(good), line.buy, line.buyPrice);
    auto invalid = order;
    ++invalid.serial;
    const int coins = side().stock[3];
    const int stock = view().balance(side(), good);
    guest.command(invalid);
    advance();
    advance();
    check(actor().kind == Worker && !actor().load && side().stock[3] == coins, "stale quote spent money");
    guest.command(order);
    guest.command(order);
    advance();
    advance();
    const int cost = line.buy * line.buyPrice;
    check(actor().kind == Trader && actor().order.task == Task::Trade && actor().load == cost &&
              actor().cargo == Resource::Gold,
          "load paid for once");
    check(person().agreement.stage == Delivery::Import && person().agreement.quota == line.buy &&
              side().stock[3] == coins - cost - person().agreement.coins,
          "wage and price held exactly once");
    check(!view().counter.site && !host.ledger()->counter.site, "stale counter after departure");
    check(distance(actor().order.p, Point{194, 170}) < .1f, "real trading post destination");
    face(post);
    advance(drive::Use);
    advance();
    check(actor().cargo == good && actor().load == line.buy && actor().order.task == Task::Deposit,
          "collected physical shipment");
    check(actor().order.target == market && view().balance(side(), good) == stock,
          "nothing credited mid-route");
    face(depot);
    advance(drive::Use);
    advance();
    check(!actor().load && actor().kind == Worker && side().trips == 1 &&
              view().balance(side(), good) == stock + line.buy,
          "alternate public depot did not receive shipment");
    check(std::ranges::count_if(view().history,
                                [&](const Statement &s) {
                                  return s.resident == resident && s.reason == Entry::Imported &&
                                         s.good == good && s.quantity == line.buy && s.coins == cost;
                                }) == 1,
          "incorrect import statement");
    auto grant = Command{Verb::Allocate,
                         int(good),
                         int(Allocation::Grant),
                         {},
                         {resident, view().families[person().family].house, depot},
                         false,
                         1};
    const int before = person().possessions[good];
    guest.command(grant);
    for (int i = 0; i < 5; i++)
      advance();
    check(person().possessions[good] == before + 1, "guest didn't collect goods");
    const auto donate = counterOrder(view(), person(), depot, CounterAction::Donate, int(good), 1);
    guest.command(donate);
    guest.command(donate);
    advance();
    advance();
    check(person().possessions[good] == before && view().balance(side(), good) == stock + line.buy,
          "one donation must be conserved");
  }
  void shelter() {
    face(tower);
    guest.command(counterOrder(view(), person(), tower, CounterAction::Rest));
    advance();
    advance();
    check(actor().inside == tower && view().control.resident == resident,
          "guest entered tower without losing control");
    const auto point = actor().p;
    advance(drive::Forward | drive::Attack);
    advance();
    check(actor().p == point && actor().inside == tower && actor().stance == Stance::Ready,
          "acted while indoors");
    guest.command(counterOrder(view(), person(), depot, CounterAction::Leave));
    advance();
    check(actor().inside == tower, "left through another building");
    guest.command(counterOrder(view(), person(), tower, CounterAction::Leave));
    advance();
    advance();
    check(!actor().inside && view().control.resident == resident && distance(actor().p, point) < .1f,
          "guest regained control at entry");
  }
  void fitting() {
    face(tailor);
    check(view().families[person().family].house, "home assigned");
    const auto fit = people::bodyFor(guest.world->personSeed(resident));
    constexpr auto shirt = people::Slot::Shirt;
    const people::Style style{people::Quality::Fine, people::Pattern::Embroidery, people::Dye::Madder, 2,
                              fit};
    const int price = priceOf(view(), {shirt, style});
    auto request =
        counterOrder(view(), person(), tailor, CounterAction::Commission, int(shirt), 0, price, style);
    auto wrong = request;
    wrong.style.fit = people::Body(1 - int(fit));
    guest.command(wrong);
    advance();
    advance();
    check(!person().preferenceOrder.active(), "wrong-body order went through");
    guest.command(request);
    for (int i = 0; i < 5; i++)
      advance();
    check(person().preferenceOrder == Request{shirt, style} && person().commissionLimit == price,
          "guest fitting and price limit");
    check(!host.ledger()->find(resident), "fitting visible in another town");
    guest.command(counterOrder(view(), person(), tailor, CounterAction::ClearCommission));
    advance();
    advance();
    check(!person().preferenceOrder.active() && !person().commissionLimit, "fitting cancellation");
  }
};
} // namespace
int main() {
  District town;
  town.trip();
  town.shelter();
  town.fitting();
  town.guest.command({Verb::Relinquish, 0, town.resident});
  town.advance();
  town.advance();
  check(!town.view().control.resident && !town.view().counter.site, "private counter not cleared on exit");
  std::printf("Guest completed a post exchange, alternate delivery, donation, shelter and fitting across "
              "%u snapshots.\n",
              town.guest.verified);
}
