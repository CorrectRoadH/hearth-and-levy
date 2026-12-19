#include "council_fixture.hpp"
#include "rts/homes.hpp"
using namespace council_test;

namespace {
struct Village : CouncilGame {
  void supplies() {
    side.stock[1] = 0;
    step(tickRate);
    check(e.kind == ErrandKind::Supply && e.good == Resource::Wood && e.stage == ErrandStage::Offered,
          "timber notice");
  }
  void pose(Point p) {
    u.p = u.prev = u.anchor = p;
    u.angle = u.lastAngle = 0;
    u.doorway = 0;
    w.rebuild();
  }
  void input(int keys, int ticks = 1, float yaw = 0, float pitch = 0) {
    while (ticks--) {
      send({Verb::Direct, keys, id, {yaw, pitch}});
      step();
    }
  }
};

void delivery() {
  Village g;
  g.supplies();
  g.mirror();
  auto request = g.errand(g.id);
  auto wrong = request;
  wrong.serial++;
  check(!g.host.request(0, wrong).empty() && !g.host.request(1, request).empty(),
        "stale or foreign job accepted");
  g.send(request);
  int bonus = g.e.reward;
  int needed = g.e.goal;
  check(g.e.active() && g.e.resident == g.id && g.t.heldCoins == bonus + g.r().agreement.coins,
        "reservation not funded");
  check(!g.host.request(0, request).empty(), "reserved twice");
  g.until([&] { return g.u.load >= needed; });
  check(!g.e.progress && g.e.active() && !g.side.stock[1], "goods teleported");
  g.mirror();
  g.until([&] { return g.e.stage == ErrandStage::Paid; });
  check(g.r().earned >= bonus && g.side.collected[1] >= needed && g.e.progress == needed &&
            !g.e.reserved() && g.logged(Entry::BonusPaid),
        "missing physical delivery or reward");
  check(!g.host.request(0, g.errand(g.id, 1)).empty(), "paid bonus refunded");
  g.mirror();
}

void returnFunds(int how) {
  Village g;
  g.supplies();
  g.send(g.errand(g.id));
  int pay = g.e.reward;
  int balance = g.side.stock[3];
  if (how == 0)
    g.send(g.errand(g.id, 1));
  if (how == 1)
    g.stop();
  if (how == 2)
    g.u.hp = 0;
  if (how == 3)
    g.host.disconnect(0);
  if (how == 4)
    g.send({Verb::Surrender});
  if (how == 5) {
    g.send({Verb::Possess, 0, g.id});
    while (g.e.active())
      g.input(0, tickRate);
  }
  g.step();
  check(!g.e.active() && !g.e.reserved() && !g.logged(Entry::BonusPaid) && g.logged(Entry::ReturnedPay),
        "unearned reward");
  check(g.side.stock[3] >= balance + pay || how == 5, "reservation lost");
  check(!g.host.request(0, g.errand(g.id, 1)).empty(), "double refund");
  g.mirror();
}

void personalWork() {
  Village g;
  g.supplies();
  g.send({Verb::Possess, 0, g.id});
  g.send(g.errand(g.id));
  auto source = g.w.objects[g.e.site].p;
  g.pose(source + Point{0, -1.57f});
  int own = g.r().possessions[Resource::Wood];
  g.input(drive::Personal, 20, 0, -.19f);
  g.input(0);
  auto &house = g.w.objects[g.u.order.target];
  check(house.id == g.family().house && g.u.load == 2, "personal route lost");
  g.pose(homeDoor(house, g.w.config.slots[0].faction) + drive::forward(house.angle) * 1.7f);
  g.input(drive::Use, 1, battle::wrap(house.angle + battle::pi));
  check(g.r().possessions[Resource::Wood] == own + 2 && !g.e.progress && g.e.active(),
        "personal harvest paid twice");
  g.input(0);
  g.pose(source + Point{0, -1.57f});
  g.input(drive::Use, 64, 0, -.19f);
  g.input(0);
  check(g.u.load >= g.e.goal && !g.e.progress && g.u.order.target == g.side.base,
        "town delivery counted early");
  g.mirror();
  g.send({Verb::Relinquish, 0, g.id});
  g.until([&] { return g.e.stage == ErrandStage::Paid; });
  check(g.side.collected[1] >= g.e.goal && g.logged(Entry::BonusPaid), "handoff lost bonus");
  g.mirror();
}

void takeover() {
  auto settings = config();
  World w(settings, Community::found);
  Community host(w);
  for (int i = 0; i < 3 * tickRate; ++i)
    host.step();
  const auto &t = host.view(0);
  const auto &e = t.errand;
  check(e.kind == ErrandKind::Build && e.stage == ErrandStage::Offered, "opening construction");
  const auto &r = t.adults.front();
  const auto &u = w.objects[r.id];
  check(u.order.task == Task::Build && u.order.target == e.site && r.agreement.progress > 0,
        "builder not working");
  const int before = w.objects[e.site].built;
  check(host.request(0, {Verb::Possess, 0, r.id}).empty(), "take over contractor");
  host.step();
  check(interaction(w, u, u.angle, u.lookPitch) == e.site, "taking over put the work out of reach");
  Command c{Verb::Errand, 0, u.id};
  c.serial = e.serial;
  check(host.request(0, transmitted(c)).empty(), "claim building task");
  for (int i = 0; i < 4 * tickRate && e.active(); ++i) {
    check(host.request(0, {Verb::Direct, drive::Use, u.id, {u.angle, u.lookPitch}}).empty(),
          "continued construction");
    host.step();
  }
  check(e.stage == ErrandStage::Paid && e.resident == u.id && w.objects[e.site].built > before,
        "seamless construction");
}

void building(bool repair) {
  Village g;
  g.side.stock[1] = 260;
  g.side.stock[2] = 160;
  int id = g.w.spawn(Tower, 0, g.side.capital + Point{0, -10}, repair);
  if (repair)
    g.w.objects[id].hp -= 100;
  g.w.rebuild();
  g.step(tickRate);
  check(g.e.site == id && g.e.kind == (repair ? ErrandKind::Repair : ErrandKind::Build),
        "misreported building job");
  int hp = g.w.objects[id].hp, progress = g.w.objects[id].built;
  g.send(g.errand(g.id));
  g.until([&] { return g.e.progress > 0; });
  check(g.e.active() && !g.logged(Entry::BonusPaid), "first hit paid entire job");
  g.mirror();
  g.until([&] { return g.e.stage == ErrandStage::Paid; });
  auto &b = g.w.objects[id];
  check(repair ? b.hp - hp >= g.e.goal : b.built - progress >= 100 * g.e.goal,
        "job failed to improve the building");
  g.mirror();
}

void convoy(bool loss) {
  Settings settings;
  settings.seed = 913;
  settings.limit = 200;
  settings.map = Map::Frontier;
  World w(settings, Community::found);
  Community host(w);
  const auto &t = host.view(0);
  const auto &e = t.errand;
  for (int n = 0; n < 3 * Community::day && e.kind != ErrandKind::Escort; ++n)
    host.step();
  check(e.kind == ErrandKind::Escort && e.stage == ErrandStage::Offered, "no returning caravan");
  auto &cart = w.objects[e.site];
  const auto *trader = t.find(cart.id);
  check(trader && trader->agreement.progress && cart.load && cart.kind == Kind::Trader,
        "empty escort target");
  Command order{Verb::Errand};
  order.serial = e.serial;
  auto treasury = w.sides[0].stock[3];
  auto held = t.heldCoins;
  auto trips = w.sides[0].trips;
  check(host.request(0, transmitted(order)).empty() && e.active(), "escort not assigned");
  const auto &guard = w.objects[e.resident];
  check(military(guard.kind) && t.heldCoins == held + e.reward &&
            w.sides[0].stock[3] == treasury - e.reward,
        "unfunded or untrained escort");
  const auto guardId = e.resident;
  const auto reward = e.reward;
  const auto earned = t.find(guardId)->earned;
  int nearby = 0;
  if (loss)
    cart.hp = 0;
  for (int n = 0; n < Community::day && e.active(); ++n) {
    host.step();
    if (e.active()) {
      nearby += distance(cart.p, guard.p) <= 9.f;
      check(w.sides[0].trips == trips && e.progress <= nearby / tickRate, "time away from cart counted");
    }
  }
  auto entry = [&](Entry reason) {
    return std::ranges::count_if(t.history, [&](const Statement &h) {
      return h.reason == reason && h.coins == reward &&
             (reason == Entry::ReturnedPay || h.resident == guardId);
    });
  };
  check(!e.active() && !e.reserved() && !host.request(0, order).empty(), "escort could be paid twice");
  if (loss) {
    check(e.stage == ErrandStage::Ended && !entry(Entry::BonusPaid) && entry(Entry::ReturnedPay) &&
              w.sides[0].trips == trips,
          "destroyed cart credited");
  } else {
    check(e.stage == ErrandStage::Paid && entry(Entry::BonusPaid) == 1 &&
              t.find(guardId)->earned >= earned + reward && w.sides[0].trips == trips + 1 &&
              nearby >= 3 * tickRate && distance(guard.p, cart.p) <= 9.f,
          "no escort present at real trade receipt");
  }
  auto view = snapshot(w, t, 0);
  World guest(settings, [](World &w) { w.managed = true; });
  TownView copy;
  wire::Reader packet(view.data);
  receiveView(packet, guest, copy, 0);
  check(copy.errand == e && copy.heldCoins == t.heldCoins && copy.history == t.history,
        "escort receipt in transit");
}

void busy() {
  for (auto map : {Map::Plains, Map::Frontier}) {
    auto s = config();
    s.map = map;
    if (map == Map::Frontier)
      s.limit = 200;
    World w(s, Community::found);
    Community host(w);
    int seconds = map == Map::Plains ? 5 : 120;
    for (int i = 0; i < seconds * tickRate + 1; i++)
      host.step();
    auto &t = host.view(0);
    check(t.errand.stage == ErrandStage::Offered, "opening job missing");
    Command c{Verb::Errand};
    c.serial = t.errand.serial;
    auto refusal = host.request(0, transmitted(c));
    if (!refusal.empty())
      std::fprintf(stderr, "Job at %d s: %s\n", seconds, refusal.c_str());
    check(t.errand.active() && t.find(t.errand.resident), "busy town unable to volunteer");
    for (int n = 0; n < Community::day && t.errand.active(); ++n)
      host.step();
    check(t.errand.stage == ErrandStage::Paid, "volunteer never completed opening job");
  }
}
} // namespace

int main() {
  delivery();
  for (int i = 0; i < 6; ++i)
    returnFunds(i);
  personalWork();
  takeover();
  building(true);
  building(false);
  busy();
  convoy(false);
  convoy(true);
  std::puts("Town errands: public and private work, personal handoff, escrow, expiry, death, "
            "disconnection, surrender, building, repairs and trade escorts passed.");
}
