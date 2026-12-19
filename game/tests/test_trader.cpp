#include "town_fixture.hpp"
using namespace town_test;
namespace {
Command appoint(int id) {
  return {Verb::TradeOffice, int(TradeOrder::Appoint), id};
}
Command policy(TradeOrder rule, TradePolicy value) {
  return {Verb::TradeOffice, int(rule), int(value)};
}
struct TradingTown : Game {
  int stall = spawn(Market, {0, -9});
  TradingTown() {
    step(tickRate);
    send(appoint(id));
    for (auto &f : t.families) {
      Command close{Verb::Household, int(HouseRule::Trade), int(Shopping::Closed), {}, {f.house}};
      close.serial = f.id;
      send(close);
    }
  }
  void mirror() {
    World guest(config(), [](World &world) { world.managed = true; });
    auto packet = snapshot(w, t, 0);
    TownView copy;
    wire::Reader in(packet.data);
    receiveView(in, guest, copy, 0);
    check(copy.market == t.market && copy.adults == t.adults, "private trade office");
    if (u.controlled()) {
      const auto &remote = guest.objects[id];
      check(remote.load == u.load && remote.cargo == u.cargo && remote.order.p == u.order.p,
            "private cart route");
      if (w.sight[0].at(u.order.p) != 2 && u.order.task == Task::Trade)
        check(!remote.order.target && !guest.valid(u.order.target), "hidden post leaked through the route");
    }
  }
  void start(TradePolicy action) {
    send(policy(TradeOrder::Foreign, action));
    send({Verb::TradePolicy, 1});
    stop();
    until([&] { return u.kind == Trader; });
    check(r().job == Job::Trade && u.id == t.market.office.resident && u.load, "wrong appointed trader");
  }
};
void taxes() {
  TradingTown g;
  check(!g.host.request(1, appoint(g.id)).empty(), "rival appointment");
  check(!g.host.request(0, appoint(g.stall)).empty(), "appointed a building");
  check(!g.host.request(0, policy(TradeOrder::Foreign, TradePolicy::Count)).empty(), "unknown mandate");
  g.send(policy(TradeOrder::Domestic, TradePolicy::Tax));
  auto route = [&](Allocation which) {
    g.send({Verb::Allocate, int(Resource::Stone), int(which), {}, {g.id, g.family().house}, false, 7});
  };
  route(Allocation::Grant);
  g.until([&] { return !g.r().visit.active(); });
  g.send({Verb::Reserve, int(Resource::Stone), 72});
  int gold = g.side.stock[3], purse = g.family().coins;
  route(Allocation::Sell);
  auto quote = g.r().visit;
  check(quote.levy && quote.levy <= quote.payment / 5 && g.t.market.office.tax(Resource::Food, 50) == 0,
        "levy");
  g.mirror();
  g.stop();
  check(!g.t.market.office.collected && g.side.stock[3] == gold && g.family().coins == purse,
        "tax on a cancelled sale");
  route(Allocation::Sell);
  quote = g.r().visit;
  g.send(policy(TradeOrder::Domestic, TradePolicy::Economy));
  g.until([&] { return !g.r().visit.active(); });
  check(g.t.market.office.collected == quote.levy &&
            g.family().coins == purse + quote.payment - quote.levy &&
            g.side.stock[3] == gold - quote.payment + quote.levy,
        "sale lost agreed rate");
  g.mirror();
  g.send(policy(TradeOrder::Domestic, TradePolicy::Defence));
  check(g.t.market.wanted[Resource::Sword] >= 4 && g.t.market.wanted[Resource::Stone] >= 27,
        "home supply mandate");
  g.send({Verb::Release, 0, 0, {}, {g.id}});
  check(!g.t.market.office.resident && !g.t.market.office.atHome(TradePolicy::Defence),
        "permanent appointment");
}
void abroad() {
  TradingTown g;
  g.side.stock[2] = 90;
  auto &office = g.t.market.office;
  g.start(TradePolicy::Tax);
  auto &a = g.r().agreement;
  check(a.stage == Delivery::Export && a.good == Resource::Stone && a.quota == 18, "surplus not exported");
  int price = a.price * a.quota;
  g.send(policy(TradeOrder::Foreign, TradePolicy::Defence));
  g.until([&] { return office.receipts > 0; }, 46);
  check(office.receipts == price && g.side.trips == 1, "shipment terms changed");
  g.until([&] { return g.r().agreement.stage == Delivery::Import; }, 35);
  check(g.r().agreement.good == Resource::Sword && g.u.cargo == Resource::Gold, "defence import not funded");
  price = g.u.load;
  g.mirror();
  g.send({Verb::TradePolicy, 0});
  g.until([&] { return office.spent > 0; }, 40);
  check(office.spent == price && g.side.trips == 2 && g.t.armoury[Resource::Sword] > 0, "delivery did not reach town");
  g.w.objects[g.id].hp = 0;
  g.step();
  check(!office.resident, "dead trader retained office");
}
void takeTheCart() {
  for (bool manual : {false, true}) {
    TradingTown g;
    g.side.stock[2] = 90;
    const auto &office = g.t.market.office;
    auto input = [&](int keys, float yaw = 0.f) {
      g.send({Verb::Direct, keys, g.id, {yaw, -.11f}});
      g.step();
    };
    auto near = [&](int id) {
      const auto &b = g.w.objects[id];
      g.u.p = g.u.prev = g.u.anchor = b.p - Point{0, b.radius() + .62f};
      g.u.doorway = 0;
      g.w.rebuild();
    };
    if (manual) {
      g.send(policy(TradeOrder::Foreign, TradePolicy::Tax));
      g.send({Verb::TradePolicy, 1});
      g.send({Verb::Possess, 0, g.id});
      near(g.stall);
      input(drive::Personal);
      check(!g.u.load && !g.r().agreement.active(), "private trader seized town goods");
      input(0);
      input(drive::Use);
      check(g.t.control.result == Result::Dispatched, "collection at the market");
    } else {
      g.start(TradePolicy::Tax);
      g.send({Verb::Possess, 0, g.id});
    }
    auto contract = g.r().agreement;
    check(contract.stage == Delivery::Export && g.u.kind == Trader && g.u.load == 18 &&
              g.u.cargo == Resource::Stone && g.u.order.task == Task::Trade,
          "lost manifest on takeover");
    const int post = g.u.order.target;
    const int price = contract.price * contract.quota;
    const int stock = g.side.stock[2];
    const auto cargo = g.u.load;
    int partnerBefore = g.host.exchange().stock[Resource::Stone];
    g.send({Verb::TradePolicy, 0});
    input(0);
    input(drive::Use);
    check(g.r().agreement == contract && g.u.load == cargo && g.side.stock[2] == stock,
          "remote or duplicate trade");
    g.mirror();
    near(post);
    input(0);
    input(drive::Use);
    check(g.u.order.task == Task::Deposit && g.u.cargo == Resource::Gold && g.u.load == price &&
              g.host.exchange().stock[Resource::Stone] == partnerBefore + cargo && !office.receipts,
          "trade exchange");
    g.mirror();
    if (manual) {
      near(g.stall);
      input(0);
      input(drive::Use);
      check(g.t.control.resident == g.id && g.u.kind == Worker, "lost control on unloading");
      g.send({Verb::Relinquish, 0, g.id});
    } else {
      g.send({Verb::Relinquish, 0, g.id});
      check(g.u.load == price && g.r().agreement.stage == Delivery::Returning, "lost goods on handover");
      g.until([&] { return g.side.trips > 0; }, 45);
    }
    check(office.receipts == price && g.side.trips == 1 && !g.u.load, "shipment not settled exactly once");
  }
}
void discovered() {
  TradingTown g;
  int other = g.w.spawn(Market, 1, {2, -2});
  Command lot{Verb::Offer, int(Resource::Wood), 8, {}, {other}, false, 1};
  check(g.host.request(1, lot).empty(), "offer setup");
  g.send({Verb::Reserve, int(Resource::Wood), 160});
  check(!g.t.market.listings[1].serial, "unknown market visible");
  g.w.sight[0].reveal(g.w.objects[other].p, 5);
  g.start(TradePolicy::Economy);
  check(g.r().agreement.partner == 1 && !g.t.market.listings[1].serial, "did not select cheaper known lot");
  g.send({Verb::TradePolicy, 0});
  g.until([&] { return g.t.market.office.spent == 8; }, 46);
  check(g.w.sides[1].earned == 8, "seller did not receive money");
}
} // namespace
int main() {
  taxes();
  takeTheCart();
  abroad();
  discovered();
  std::puts("Trade office passed. Appointment, tax, defence, economy, settlement and visibility.");
}
