// Random orders from another computer and damaged messages from a host. Whatever arrives, the match has
// to go on, keep its books in order and come back from its save exactly as it was.
#include "frontier_fixture.hpp"
#include "rts/session.hpp"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <random>
#include <thread>

using namespace frontier_test;
using battle::Point;
namespace people = battle::people;
namespace {
struct Dice {
  std::mt19937 source;
  int below(int n) { return n > 0 ? int(source() % unsigned(n)) : 0; }
  bool chance(int percent) { return below(100) < percent; }
  // Mostly small, as in real orders, and now and then absurd.
  int number() {
    const int kind = below(10);
    return below(kind < 6 ? 12 : kind < 8 ? 64 : kind < 9 ? 1024 : 65536);
  }
  int of(const std::vector<int>& values) { return values.empty() ? 1 : values[below(int(values.size()))]; }
};

// What a player could name in an order: their own people and homes, buildings, strangers and tickets.
struct Names {
  std::vector<int> adults, homes, own, others, tickets;
  Names(const World& w, const TownView& t, int player) {
    for (const auto& r : t.adults)
      adults.push_back(r.id);
    for (const auto& f : t.families) {
      homes.insert(homes.end(), {f.id, f.house});
      tickets.push_back(f.id);
      for (const auto& spare : f.spares)
        if (spare.serial)
          tickets.push_back(spare.serial);
    }
    tickets.insert(tickets.end(), {t.leader.serial, t.errand.serial, t.war.serial});
    for (const auto& o : w.objects)
      if (o.id)
        (o.owner == player && building(o.kind) ? own : others).push_back(o.id);
  }
};

Command wild(const World& w, const Names& names, Dice& dice) {
  Command c;
  do
    c.verb = Verb(dice.below(int(Verb::Hero) + 1));
  while (c.verb == Verb::Surrender);
  const auto choices = [&] {
    switch (c.verb) {
    case Verb::Hero: return int(HeroOrder::Count);
    case Verb::Justice: return int(Justice::Count);
    case Verb::Relations: return int(Relations::Count);
    case Verb::Fishery: return int(Fishery::Count);
    case Verb::Ordnance: return int(Ordnance::Count);
    case Verb::Counter: return int(CounterAction::Count);
    case Verb::FieldOrder: return int(FieldOrder::Count);
    default: return 0;
    }
  }();
  c.value = choices ? dice.below(choices) : dice.number();
  const auto id = [&] {
    const int kind = dice.below(20);
    return std::max(1, kind < 9 ? dice.of(names.adults) : kind < 13 ? dice.of(names.own) : kind < 16 ? dice.of(names.homes)
                       : kind < 19 ? dice.of(names.others) : 1 + dice.below(maxObjects - 1));
  };
  const auto beside = [&](Point p, int metres) {
    return clampToMap({p.x + float(dice.below(metres * 20 + 1) - metres * 10) / 10,
                       p.z + float(dice.below(metres * 20 + 1) - metres * 10) / 10});
  };
  const int landmark = dice.of(dice.chance(70) ? names.own : names.others);
  c.p = beside(landmark < int(w.objects.size()) ? w.objects[landmark].p : Point{}, dice.chance(90) ? 25 : 300);
  c.end = beside(c.p, 20);
  c.target = dice.chance(60) ? id() : dice.number();
  for (int left = dice.chance(55) ? 1 : dice.below(dice.chance(90) ? 12 : maxSelection + 1); left > 0; --left)
    c.ids.push_back(id());
  c.append = dice.chance(20);
  c.rate = dice.number();
  c.serial = dice.chance(60) ? std::max(0, dice.of(names.tickets)) : dice.below(dice.chance(70) ? 400 : 1000000001);
  c.style = {people::Quality(dice.below(4)), people::Pattern(dice.below(5)), people::Dye(dice.below(8)),
             uint8_t(dice.below(8)), people::Body(dice.below(3))};
  return c;
}

void books(const World& w, const TownView& t, int player) {
  const auto within = [](const auto& amounts, int most) {
    return std::ranges::all_of(amounts, [&](int n) { return n >= 0 && n < most; });
  };
  bool good = within(w.sides[player].stock, 1000000) && within(t.armoury.amounts, 100000) &&
              within(t.granary.amounts, 100000) && t.heldCoins >= 0 && t.heldMeals >= 0;
  for (const auto& f : t.families)
    good &= f.coins >= 0 && f.pantry >= 0 && f.firewood >= 0 && f.held >= 0;
  for (const auto& home : t.homes)
    good &= within(home.stock.amounts, 10000);
  check(good, "a random order spoiled the books of the town");
}

Settings scene(Map map, uint32_t seed, bool lan) {
  Settings s;
  s.map = map;
  s.seed = seed;
  s.limit = 200;
  for (int i = 0; i < players; ++i) {
    s.slots[i].seat = i ? Seat::Normal : Seat::Human;
    s.slots[i].team = lan ? i % 2 : i;
  }
  if (lan)
    s.slots[1].seat = Seat::Open;
  return s;
}

void guest(Map map, uint32_t seed, int ticks) {
  Dice dice{std::mt19937(seed)};
  Session host, player;
  host.settings = scene(map, seed, true);
  check(host.host(0, true) && player.join("127.0.0.1:" + std::to_string(host.port()), "Guest", Faction::Rome),
        "cannot listen or join");
  const auto pump = [&](auto ready) {
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    while (!ready()) {
      host.update(0);
      player.update(0);
      check(host.online() && player.online() && std::chrono::steady_clock::now() < limit,
            "a random order cost the connection");
      std::this_thread::yield();
    }
  };
  pump([&] { return player.mode == Mode::Guest; });
  auto profile = player.settings.slots[1];
  profile.ready = true;
  player.ready(profile);
  pump([&] { return host.settings.slots[1].ready; });
  check(host.startFromLobby(), "cannot start");
  pump([&] { return player.verified > 0; });
  for (int tick = 0; tick < ticks && !host.world->finished(); ++tick) {
    const Names names(*player.world, *player.ledger(), 1);
    for (int left = dice.below(12); left > 0; --left)
      player.command(wild(*player.world, names, dice));
    const auto seen = player.verified;
    host.update(1. / tickRate);
    if (!host.world->finished())
      pump([&] { return player.verified > seen; });
    books(*player.world, *player.ledger(), 1);
  }
}

void restored(Map map, uint32_t seed, int ticks) {
  Dice dice{std::mt19937(seed)};
  Session first, second;
  first.settings = scene(map, seed, false);
  first.settings.slots[0].hero = map == Map::Plains;
  check(first.start(), "cannot start");
  for (int tick = 0; tick < ticks && !first.world->finished(); ++tick) {
    const Names names(*first.world, *first.ledger(), 0);
    for (int left = dice.below(12); left > 0; --left)
      first.command(wild(*first.world, names, dice));
    first.update(1. / tickRate);
    books(*first.world, *first.ledger(), 0);
  }
  if (first.world->finished())
    return;
  first.settle();
  const auto clock = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto file = std::filesystem::temp_directory_path() / ("iso-wild-" + std::to_string(clock) + ".town");
  const bool kept = first.save(file) && second.load(file);
  std::error_code ignored;
  std::filesystem::remove(file, ignored);
  check(kept && second.world->digest() == first.world->digest() &&
            snapshot(*second.world, *second.ledger(), 0).data == snapshot(*first.world, *first.ledger(), 0).data,
        "a match full of random orders came back differently");
}

int damaged(int messages) {
  Dice dice{std::mt19937(5)};
  Session host;
  host.settings = scene(Map::Frontier, 913, false);
  check(host.start(), "cannot start");
  for (int tick = 0; tick < 600; ++tick)
    host.update(1. / tickRate);
  const auto good = snapshot(*host.world, *host.ledger(), 0).data;
  std::unique_ptr<World> world;
  TownView view;
  int refused = 0;
  for (int i = 0; i < messages; ++i) {
    if (i % 100 == 0) {
      world = std::make_unique<World>(host.settings, [](World& w) { w.managed = true; });
      view = {};
    }
    auto data = good;
    for (int left = dice.chance(60) ? 1 : 1 + dice.below(12); left > 0; --left) {
      const int at = 5 + dice.below(int(data.size()) - 5);
      if (dice.chance(5))
        data.resize(size_t(at) + 1);
      else
        data[at] = uint8_t(dice.chance(50) ? dice.below(256) : data[at] ^ 1 << dice.below(8));
    }
    try {
      wire::Reader reader(data);
      receiveView(reader, *world, view, 0);
      // What was believed is read again by the interface.
      (void)snapshot(*world, view, 0);
      (void)view.provisions(*world);
      (void)view.watchReport(*world, 0);
    } catch (const wire::Error&) {
      ++refused;
    }
  }
  return refused;
}
}  // namespace

int main() try {
  guest(Map::Frontier, 11, 900);
  guest(Map::Estuary, 12, 900);
  restored(Map::Frontier, 21, 1800);
  restored(Map::Estuary, 22, 1800);
  restored(Map::Plains, 23, 1800);
  const int refused = damaged(3000);
  check(refused > 1000, "damaged views were believed");
  std::printf("Random orders left the matches intact, and %d of 3000 damaged views were refused.\n", refused);
} catch (const std::exception& e) {
  std::fprintf(stderr, "Wild orders check failed: %s\n", e.what());
  return 1;
}
