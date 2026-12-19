#include "town_fixture.hpp"
#include "rts/session.hpp"
#include "rts/homes.hpp"
#include <chrono>
#include <filesystem>
#include <thread>

using namespace town_test;

namespace {
Settings rival(bool fog = true) {
  Settings s;
  s.fog = fog;
  s.slots[1].faction = Faction::Barbarian;
  return s;
}

void seats() {
  Settings defaults;
  check(defaults.valid() && defaults.slots[0].faction == Faction::Medieval &&
            defaults.slots[1].faction == Faction::Rome && defaults.slots[2].faction == Faction::Greek &&
            defaults.slots[3].faction == Faction::Medieval, "optional rival changed normal seats");
  for (Seat seat : {Seat::Human, Seat::Open, Seat::Closed, Seat::Easy, Seat::Normal, Seat::Hard}) {
    auto s = rival();
    s.slots[1].seat = seat;
    s.slots[2].seat = Seat::Normal; // Always have an opponent independent of slot 1.
    check(s.valid() == s.slots[1].bot(), "raider outside an AI seat");
    for (auto type : {wire::Message::Lobby, wire::Message::TownSave}) {
      wire::Writer send(type);
      send.settings(s);
      bool accepted = false;
      try {
        wire::Reader in(send.data);
        auto received = in.settings();
        in.finish();
        accepted = true;
        check(received.slots[1].raiders() && received.slots[1].seat == seat, "rival lost on wire");
      } catch (const wire::Error &) {
      }
      check(accepted == s.slots[1].bot(), "invalid rival seat accepted on wire");
    }
  }
  auto invalid = rival();
  invalid.slots[1].faction = Faction::Count;
  check(!invalid.valid(), "invalid AI faction");
  Session guest;
  check(!guest.join("127.0.0.1", "Guest", Faction::Barbarian) && guest.mode == Mode::Local,
        "guest requested AI-only profile");
  auto hostile = rival().slots[1];
  hostile.name = "Guest";
  guest.ready(hostile);
  check(guest.settings.slots[0].faction == Faction::Medieval, "changed human profile to raiders");
}

int lumber(Faction faction) {
  auto s = rival();
  s.slots[1].faction = faction;
  World w(s, village);
  Community host(w);
  const auto &t = host.view(1);
  Command hold{Verb::Hold};
  for (const auto &r : t.adults)
    hold.ids.push_back(r.id);
  check(host.request(1, hold).empty(), "keep comparison labour isolated");
  auto worker = t.adults.front().id;
  auto tree = w.nearest(-1, w.objects[worker].p, Tree);
  auto stock = w.sides[1].stock[1];
  auto logs = w.objects[tree].amount;
  check(host.request(1, {Verb::Assign, int(Job::Timber), 0, {}, {worker}}).empty(), "assign woodcutter");
  for (int i = 0; i < 30 * tickRate && !w.sides[1].collected[1]; ++i)
    host.step();
  int taken = logs - w.objects[tree].amount;
  check(taken == 14 && w.sides[1].collected[1] == taken && w.sides[1].stock[1] == stock + taken,
        "wood bonus minted timber instead of cutting it");
  return w.tick;
}

void lobby() {
  Session host, guest;
  host.settings = rival();
  check(host.host(0, true), "host a mixed lobby");
  check(guest.join("127.0.0.1:" + std::to_string(host.port()), "Guest", Faction::Greek), "join mixed lobby");
  auto pump = [&](auto settled) {
    auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!settled() && std::chrono::steady_clock::now() < until) {
      host.update(0);
      guest.update(0);
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(settled(), "timed out waiting for a network view");
  };
  pump([&] { return guest.mode == Mode::Guest; });
  check(guest.local == 2 && guest.settings.slots[1].raiders(), "guest displaced the rival");
  auto me = guest.settings.slots[guest.local];
  me.ready = true;
  guest.ready(me);
  pump([&] { return host.settings.slots[guest.local].ready; });
  check(host.start(), "ready a three-way town");
  pump([&] { return guest.ledger() && !guest.ledger()->adults.empty(); });
  check(guest.world->config.slots[1].raiders() && !guest.world->sides[1].base &&
            guest.world->sides[1].stock == Stock{}, "guest learned a rival's private stock");
  host.update(.05);
  pump([&] { return guest.world->tick == host.world->tick; });
}

// The two towns below have established watches so that route choice,
// household consent and actual delivery can be isolated from training.
void border(World &w) {
  w.managed = true;
  for (int i = 0; i < players; ++i) {
    auto &side = w.sides[i];
    if (i >= 2) {
      side.defeated = 0;
      continue;
    }
    auto centre = side.capital = {i ? 46.f : -46.f, 0};
    side.base = w.spawn(Town, i, centre);
    side.stock = {300, 220, i ? spec(Barracks).cost[2] - 8 : 90, 220};
    for (int j = 0; j < 4; ++j)
      w.spawn(House, i, centre + Point{-9, 6.f * j - 9});
    w.spawn(Market, i, centre + Point{0, 11});
    w.spawn(Farm, i, centre + Point{0, -11});
  }
  w.spawn(Depot, 0, {-19, 0});
  w.spawn(Worker, 0, {-40, -5});
  for (int j = 0; j < 8; ++j) {
    auto &u = w.objects[w.spawn(Guard, 1, {38.f + 2 * (j % 4), -3.f + 6 * (j / 4)})];
    while (!jobAllowed(Job::Watch, u.appearance))
      ++u.appearance;
  }
}

void timberMarket() {
  World w(rival(false), border);
  w.sides[1].stock = {48, 340, 12, 220};
  Community host(w);
  const auto &stall = host.view(1).market.listings[1];
  for (int i = 0; i < 30 * tickRate && !stall.serial; ++i)
    host.step();
  check(stall.serial && stall.good == Resource::Wood && stall.quantity > 0 &&
            host.view(0).market.listings[1].serial == stall.serial, "missing public timber offer");
  const int before = w.sides[1].stock[1], units = stall.quantity;
  Command cancel{Verb::Withdraw, 0, stall.serial, {}, {stall.market}};
  check(host.request(1, cancel).empty() && !stall.serial && !host.view(0).market.listings[1].serial &&
            !host.request(1, cancel).empty() && w.sides[1].stock[1] == before + units,
        "surplus timber was lost or reclaimed twice");
}

void expedition(bool fog, bool resupplied, bool negotiate = true) {
  World w(rival(fog), border);
  Community host(w);
  const auto &t = host.view(1);
  auto &c = t.war;
  for (auto &r : const_cast<TownView &>(t).adults) {
    r.choice = r.job = Job::Watch;
    r.nextPay = Community::day / 4;
  }
  check(host.request(1, {Verb::TradePolicy, 0}).empty(), "disable relief for isolated shortage");
  check(host.request(1, {Verb::Plan, int(Barracks), 0, {57, -10}}).empty(), "request stone");
  for (int i = 0; i < 10 * tickRate; ++i)
    host.step();
  check(!c.declarations && !c.active(), "brief shortage caused immediate war");
  if (resupplied) {
    w.sides[1].stock[2] += 8;
    for (int i = 0; i < 90 * tickRate; ++i)
      host.step();
    check(!c.declarations && !c.active(), "attacked after delivery");
    return;
  }
  for (int i = 0; i < 75 * tickRate && !c.active(); ++i)
    host.step();
  check(c.cause() && c.cause()->majority(int(t.families.size())) && c.reason == Resource::Stone,
        "no majority for a genuine shortage");
  if (fog) {
    check(c.stage == WarStage::Scout && c.away == 1 && !c.declarations && c.rival == -1,
          "read through the fog or launched a blind attack");
    return;
  }
  check(c.stage == WarStage::Muster && c.site == Depot && c.rival == 0 && c.sent == 4 &&
            c.ready >= c.reserve && !c.delivered, "did not size a raid to the known stores and shortage");
  auto notice = host.view(0).war.incoming[1];
  check(notice.quantity == 8 && notice.good == Resource::Stone, "asked for more than the bill");
  if (!negotiate) {
    int before = w.sides[0].stock[2];
    for (int i = 0; i < 80 * tickRate && c.stage != WarStage::Return; ++i)
      host.step();
    int carried = 0;
    for (const auto &r : t.adults)
      carried += r.post.spoils;
    check(c.stage == WarStage::Return && c.outcome == WarOutcome::Captured && carried &&
              carried == c.carried && carried <= notice.quantity && !c.delivered &&
              w.sides[0].stock[2] + carried == before, "raid created or teleported stock");
    for (int i = 0; i < 80 * tickRate && c.stage != WarStage::Recover; ++i)
      host.step();
    check(c.stage == WarStage::Recover && c.delivered == carried && !c.carried, "raiders did not return");
    return;
  }
  Command agree{Verb::War, int(WarOrder::Settle), 1};
  agree.serial = notice.tick;
  const int stone = w.sides[0].stock[2];
  check(host.request(0, agree).empty(), "rival failed to honour terms");
  check(c.stage == WarStage::Collect && c.pledged == 8 && !c.delivered && w.sides[0].stock[2] == stone - 8,
        "goods did not enter escrow");
  for (int i = 0; i < 100 * tickRate && c.stage != WarStage::Recover; ++i)
    host.step();
  check(c.outcome == WarOutcome::Treaty && c.delivered == 8 && !c.pledged,
        "rival failed to carry the agreed goods home");
}

void settlement() {
  Session game, restored;
  game.settings = rival();
  game.settings.map = Map::Frontier;
  check(game.start(), "found a raider settlement");
  auto &w = *game.world;
  auto founders = w.actors;
  check(!w.count(1, Guard) && !w.count(1, Bowman), "spawned a free army");
  for (int i = 0; i < 110 * tickRate; ++i)
    game.update(1. / tickRate);
  check(w.count(1, Guard) && w.count(1, Palisade, false), "watch and palisade never mobilised");
  for (int id : w.actors) {
    const auto &u = w.objects[id];
    if (u.owner != 1)
      continue;
    check(u.outfit.fits(battle::people::bodyFor(w.personSeed(id))), "lost fit on issued outfit");
    if (military(u.kind))
      check(std::ranges::find(founders, id) != founders.end() && jobAllowed(Job::Watch, u.appearance),
            "invented a new or ineligible soldier");
  }
  for (int id : w.structures) {
    const auto &b = w.objects[id];
    if (b.owner == 1 && residence(b.kind))
      check(homeDoor(b, Faction::Barbarian) == homeDoor(b, Faction::Medieval), "threshold off floor plan");
  }
  namespace fs = std::filesystem;
  auto file = fs::temp_directory_path() /
              ("raiders-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".sav");
  check(game.save(file), "save with an AI rival");
  auto ok = restored.load(file);
  fs::remove(file);
  check(ok && restored.settings.slots[1].raiders() && restored.world->digest() == w.digest(),
        "replay lost the rival or diverged");
  restored.pause(false);
  for (int i = 0; i < 5 * tickRate; ++i) {
    game.update(1. / tickRate);
    restored.update(1. / tickRate);
  }
  check(restored.world->digest() == w.digest(), "replayed behaviour drifted after restoration");
}
} // namespace

int main() {
  seats();
  lobby();
  check(lumber(Faction::Barbarian) < lumber(Faction::Rome), "same work rate as a normal camp");
  timberMarket();
  expedition(false, true);
  expedition(true, false);
  expedition(false, false);
  expedition(false, false, false);
  settlement();
  std::puts("Raider seats, labour, fog, household votes, treaty delivery, training and saved replay passed.");
}
