#include "frontier_fixture.hpp"
#include "rts/session.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>
#include <utility>

using namespace frontier_test;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {
struct Files {
  fs::path root =
      fs::temp_directory_path() /
      ("iso-town-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::path town = root / "town.sav", damaged = root / "damaged.sav", lan = root / "host.sav";
  Files() { check(fs::create_directory(root), "cannot reserve scratch directory"); }
  ~Files() {
    std::error_code ec;
    for (const auto &file : {town, damaged, lan, root})
      fs::remove(file, ec);
  }
};

// The world digest covers the simulation. The private view also covers
// ownership, uncollected earnings, work in progress and fog of war.
struct State {
  uint64_t digest;
  wire::Bytes settings, view;
  explicit State(const Session &s) {
    check(s.world && s.world->managed && s.ledger(), "missing settlement");
    wire::Writer lobby(wire::Message::Lobby);
    lobby.settings(s.settings);
    settings = std::move(lobby.data);
    digest = s.world->digest();
    view = snapshot(*s.world, *s.ledger(), s.local).data;
  }
  bool operator==(const State &) const = default;
};

void policy(Session &s, LeadershipOrder op, int value, int offset = 0) {
  Command order{Verb::Leadership, int(op), value};
  order.serial = s.ledger()->leader.serial + offset;
  s.command(order);
}

void advance(Session &s, int ticks) {
  const int end = s.world->tick + ticks;
  for (int i = 0; i < ticks; ++i)
    s.update(1. / tickRate);
  check(!s.world->finished() && s.world->tick == end, "simulation stopped unexpectedly");
}

void local(const Files &files) {
  Session original, restored;
  original.settings.map = Map::Frontier;
  original.settings.seed = 913;
  original.settings.limit = 200;
  original.settings.skills = {6, 3, 70};
  original.settings.slots[0].name = "Steward";
  original.settings.slots[1].name = "Rome";
  check(original.start(), "local start");
  auto &town = *original.ledger();
  const auto &leader = town.leader;
  check(town.families.size() == 32, "unexpected founding households");
  policy(original, LeadershipOrder::Appoint, town.adults.front().id);
  policy(original, LeadershipOrder::Goal, int(TownGoal::Food), 1);
  policy(original, LeadershipOrder::Style, int(LeadershipStyle::Reward), 2);
  policy(original, LeadershipOrder::Bonus, 3, 3);
  policy(original, LeadershipOrder::Tax, 20, 4);
  original.command({Verb::Charter, int(Charter::Wages)});
  original.command({Verb::Pledge, int(Job::Cook), 1});
  original.command({Verb::Reserve, int(Resource::Food), 380});
  auto working = [&] {
    return leader.active() && leader.progress && leader.bonuses && town.heldCoins &&
           std::ranges::any_of(town.adults, [](const Resident &r) { return r.agreement.publicWork(); });
  };
  while (!working() && original.world->tick < Community::day)
    advance(original, 1);
  check(working() && leader.current == TownGoal::Food && leader.tax == 20 && leader.reward == 3 &&
            std::ranges::any_of(town.families, [](const Family &f) { return f.civic.levy > 0; }),
        "no partial promise, paid work and pending income tax");
  const State first(original);
  check(original.save(files.town) && State(original) == first, "saving changed a live town");
  check(restored.load(files.town) && restored.paused && State(restored) == first,
        "local restore mismatch");
  restored.update(2.);
  check(State(restored) == first, "work advanced while paused");

  // Failures must not replace a running world or alter its replay history.
  restored.pause(false);
  fs::copy_file(files.town, files.damaged);
  fs::resize_file(files.damaged, fs::file_size(files.damaged) - 1);
  check(!restored.load(files.damaged) && !restored.paused && State(restored) == first,
        "truncated save changed the active town");
  {
    std::ofstream bad(files.damaged, std::ios::binary | std::ios::trunc);
    bad << "This is not a settlement save.";
    check(bad.good(), "cannot create invalid fixture");
  }
  check(!restored.load(files.damaged) && State(restored) == first,
        "invalid file replaced the active town");

  fs::copy_file(files.town, files.damaged, fs::copy_options::overwrite_existing);
  {
    std::fstream stream(files.damaged, std::ios::binary | std::ios::in | std::ios::out);
    stream.seekg(-1, std::ios::end);
    const auto byte = stream.get();
    stream.seekp(-1, std::ios::end);
    stream.put(char(byte ^ 1));
    check(stream.good(), "cannot change checksum");
  }
  check(!restored.load(files.damaged) && State(restored) == first, "corrupt checksum accepted");

  // Continue through collection, issue another order and overwrite the
  // slot. Loading that slot over a different live town must replay both eras.
  for (auto *s : {&original, &restored}) {
    advance(*s, Community::day - s->world->tick + 1);
    check(s->ledger()->leader.taxes > 0, "first collection missing");
    policy(*s, LeadershipOrder::Style, int(LeadershipStyle::Entrust));
    s->command({Verb::Formation, int(Formation::Square)});
    advance(*s, 3 * tickRate);
    check(s->ledger()->leader.entrusted() && s->world->sides[0].formation == Formation::Square,
          "post-restore orders lost");
  }
  const State second(original);
  check(State(restored) == second && restored.save(files.town), "continuation or second save failed");
  advance(restored, 5 * tickRate);
  check(restored.load(files.town) && restored.paused && State(restored) == second,
        "re-save lost history");
  restored.pause(false);
  advance(restored, tickRate);
  advance(original, tickRate);
  check(State(original) == State(restored), "resumed settlement drifted");
  Session lobby;
  check(lobby.restoreTown(files.town) && lobby.restoring() && !lobby.world && !lobby.start(),
        "lobby exposed a partial town or started a second match");
  lobby.cancelRestore();
  check(!lobby.restoring() && !lobby.world, "cancel left a staged town");
  check(lobby.restoreTown(files.town), "cannot re-open a cancelled save");
  int percent = 0;
  while (lobby.restoring()) {
    check(lobby.restorePercent() >= percent && lobby.restorePercent() <= 100 && !lobby.world,
          "incorrect progress or world exposed early");
    percent = lobby.restorePercent();
    lobby.update(1.);
  }
  check(lobby.paused && State(lobby) == second, "incremental lobby restore mismatch");
  std::printf("Local save restored active shifts, wages and %d coins collected at payday.\n",
              leader.taxes);
}

void muster(const Files &files) {
  Session army, restored;
  army.settings.map = Map::Frontier;
  army.settings.limit = 200;
  army.settings.seed = 913;
  army.settings.muster = true;
  check(army.start() && army.world->tick == Community::musterTicks, "Muster did not finish");
  army.command({Verb::Formation, int(Formation::Square)});
  advance(army, 6);
  check(army.save(files.damaged), "cannot save the assembled army");
  check(restored.restoreTown(files.damaged), "cannot stage the opening");
  restored.update(0.);
  check(restored.restoring() && !restored.world, "Muster blocked the lobby during restore");
  while (restored.restoring())
    restored.update(0.);
  check(restored.paused && State(army) == State(restored), "Muster restore skipped training or orders");
}

void control(const Files &files) {
  Session player;
  check(player.start(), "cannot start a personal shift");
  auto resident = player.ledger()->adults.front().id;
  player.pause(true);
  player.command({Verb::Possess, 0, resident});
  check(!player.save(files.damaged), "saved with an uncommitted order");
  player.pause(false);
  advance(player, 1);
  check(player.ledger()->control.resident == resident && player.save(files.damaged),
        "cannot save during a first person shift");
  {
    // The restored town starts from the view of the council.
    Session back;
    check(back.load(files.damaged) && back.world->digest() == player.world->digest(), "first person shift lost");
    back.pause(false);
    advance(back, 1);
    check(!back.ledger()->control.resident && !back.world->objects[resident].controlled(), "resident still led on foot");
    back.command({Verb::Possess, 0, resident});
    advance(back, 1);
    check(back.ledger()->control.resident == resident, "cannot return to the same resident");
    check(back.save(files.damaged), "cannot save the continued shift");
    Session again;
    check(again.load(files.damaged) && again.world->digest() == back.world->digest(), "continued shift drifted");
  }
  player.command({Verb::Direct, 1, resident, {.3f, -.2f}});
  advance(player, 5);
  player.command({Verb::Relinquish, 0, resident});
  advance(player, 1);
  const State after(player);
  check(player.save(files.damaged) && player.load(files.damaged) && State(player) == after,
        "first person orders failed to replay after release");

  Session old;
  check(old.start(false), "cannot start skirmish");
  advance(old, tickRate);
  const auto digest = old.world->digest();
  check(old.save(files.damaged), "skirmish save failed");
  {
    std::fstream stream(files.damaged, std::ios::binary | std::ios::in | std::ios::out);
    stream.put(char(0x15));
    check(stream.good(), "cannot reconstruct previous skirmish header");
  }
  advance(old, tickRate);
  check(old.load(files.damaged) && old.world->digest() == digest, "previous skirmish file failed");
}

struct Match {
  Session host, guest;

  template <class Done> void pump(Done done) {
    auto deadline = std::chrono::steady_clock::now() + 8s;
    while (!done()) {
      host.update(0.);
      guest.update(0.);
      check(host.online() && guest.online() && std::chrono::steady_clock::now() < deadline,
            "save test loopback timeout");
      std::this_thread::yield();
    }
  }

  void connect() {
    host.settings.slots[1].seat = Seat::Open;
    host.settings.slots[1].ready = false;
    check(host.host(0, true) &&
              guest.join("127.0.0.1:" + std::to_string(host.port()), "Neighbour", Faction::Rome),
          "cannot open local session");
    pump([&] { return guest.mode == Mode::Guest; });
    check(guest.local == 1 && !host.settings.slots[1].ready, "unexpected lobby assignment");
  }

  void ready(std::string name, Faction faction = Faction::Rome) {
    auto profile = guest.settings.slots[1];
    profile.name = name;
    profile.faction = faction;
    profile.ready = true;
    guest.ready(profile);
    pump([&] {
      const auto &a = host.settings.slots[1];
      const auto &b = guest.settings.slots[1];
      return a.ready && b.ready && a.name == name && b.name == name && a.faction == faction &&
             b.faction == faction;
    });
  }

  void team(int number) {
    host.settings.slots[1].team = number;
    host.settings.slots[1].ready = false;
    host.changed();
    pump([&] { return guest.settings.slots[1].team == number && !guest.settings.slots[1].ready; });
    ready("Neighbour");
  }

  // A marker on the same TCP stream guarantees the preceding guest
  // commands have reached the host before its next tick.
  void barrier(const char *marker) {
    guest.say(marker);
    pump([&] { return !host.chat.empty() && host.chat.back().text == marker; });
  }

  void play(int ticks, int tax) {
    for (int i = 0; i < ticks; ++i) {
      advance(host, 1);
      pump([&] { return guest.world->tick == host.world->tick; });
    }
    const auto &theirTown = *guest.ledger();
    check(theirTown.leader.tax == tax && host.ledger()->leader.tax == 5 &&
              !theirTown.find(host.ledger()->leader.resident) && !guest.world->sides[0].stock[3] &&
              guest.world->sides[1].stock == host.world->sides[1].stock,
          "private books crossed town boundaries");
  }
};

void network(const Files &files) {
  Match live;
  live.connect();
  live.ready("Neighbour");
  check(live.host.start(), "cannot start hosted town");
  live.pump([&] { return live.guest.verified == 1; });
  for (auto *s : {&live.host, &live.guest}) {
    policy(*s, LeadershipOrder::Appoint, s->ledger()->adults.front().id);
    policy(*s, LeadershipOrder::Tax, s->authority() ? 5 : 25, 1);
  }
  live.barrier("Ready");
  live.play(8 * tickRate, 25);
  const State server(live.host);
  const auto client = snapshot(*live.guest.world, *live.guest.ledger(), 1).data;
  check(!live.guest.save(files.lan) && !fs::exists(files.lan), "guest saved the match");
  check(live.host.save(files.lan), "host could not save");
  check(!live.guest.load(files.lan) && !live.host.load(files.lan) && State(live.host) == server,
        "live match replaced by a load");

  Match back;
  back.connect();
  check(!back.host.load(files.lan) && !back.host.world, "unready guest accepted");
  back.ready("Someone else");
  check(!back.host.load(files.lan) && !back.host.world, "mismatched guest received a private town");
  back.ready("Neighbour", Faction::Greek);
  check(!back.host.load(files.lan) && !back.host.world, "wrong faction accepted");
  back.team(2);
  check(!back.host.load(files.lan) && !back.host.world, "wrong team accepted");
  back.team(1);
  check(!back.guest.restoreTown(files.lan) && !back.host.restoreTown(files.town),
        "guest restore or local file in LAN lobby");
  check(back.host.restoreTown(files.lan) && !back.host.world, "failed to stage LAN restore");
  back.pump([&] { return !back.host.restoring(); });
  check(back.host.paused && State(back.host) == server,
        "host did not restore the saved town");
  back.pump([&] { return back.guest.verified && back.guest.paused; });
  check(back.guest.verified == 1 && snapshot(*back.guest.world, *back.guest.ledger(), 1).data == client,
        "guest replayed history or received the wrong private view");
  back.host.pause(false);
  back.pump([&] { return !back.guest.paused; });
  for (auto *m : {&live, &back}) {
    policy(m->guest, LeadershipOrder::Tax, 15);
    m->barrier("New tax");
    m->play(2 * tickRate, 15);
  }
  check(State(live.host) == State(back.host) &&
            snapshot(*back.guest.world, *back.guest.ledger(), 1).data ==
                snapshot(*live.guest.world, *live.guest.ledger(), 1).data,
        "resumed multiplayer drifted");
  back.guest.leave();
  for (int i = 0; i < 1000 && back.host.settings.slots[1].seat == Seat::Human; ++i) {
    back.host.update(0.);
    std::this_thread::sleep_for(1ms);
  }
  check(back.host.settings.slots[1].seat == Seat::Open, "seat still taken");
  advance(back.host, 1);
  check(back.host.world->config.slots[1].seat == Seat::Normal, "the council did not take over");
  advance(back.host, 3 * tickRate);
  check(back.host.save(files.town), "cannot save after a player left");

  // The match goes on without that seat, and nobody can sit down in it.
  Match later;
  later.host.settings.slots[1].seat = Seat::Open;
  check(later.host.host(0, true), "cannot open the second session");
  check(later.host.restoreTown(files.town), "cannot stage a match with an abandoned seat");
  while (later.host.restoring())
    later.host.update(0.);
  check(later.host.world && State(later.host) == State(back.host), "abandoned seat drifted");

  // Players find their seats by name. A stranger is turned away.
  Match reunion;
  check(reunion.host.host(0, true), "cannot open the reunion");
  reunion.host.await(live.host.settings);
  check(reunion.host.awaiting() && reunion.host.awaits(1) && reunion.host.settings.slots[1].seat == Seat::Open,
        "former seat not kept free");
  const auto address = "127.0.0.1:" + std::to_string(reunion.host.port());
  check(reunion.guest.join(address, "Stranger", Faction::Greek), "stranger cannot dial");
  for (int i = 0; i < 4000 && reunion.guest.online(); ++i) {
    reunion.host.update(0.);
    reunion.guest.update(0.);
    std::this_thread::sleep_for(1ms);
  }
  check(!reunion.guest.online() && reunion.host.awaits(1) && reunion.guest.status.contains("former players"),
        "stranger took a kept seat");
  check(reunion.guest.join(address, "Neighbour", Faction::Greek), "former player cannot dial");
  reunion.pump([&] { return reunion.guest.mode == Mode::Guest; });
  check(!reunion.host.awaits(1) && reunion.guest.settings.slots[1].faction == Faction::Rome &&
            !reunion.guest.settings.slots[1].ready,
        "former seat not returned");
  check(!reunion.host.restoreTown(files.lan), "match resumed before everyone was ready");
  auto profile = reunion.guest.settings.slots[1];
  profile.faction = Faction::Greek;
  profile.ready = true;
  reunion.guest.ready(profile);
  reunion.pump([&] { return reunion.host.settings.slots[1].ready; });
  check(reunion.host.settings.slots[1].faction == Faction::Rome, "a kept seat changed its people");
  check(reunion.host.restoreTown(files.lan, true), "cannot resume with everyone back");
  reunion.pump([&] { return !reunion.host.restoring(); });
  check(State(reunion.host) == server && !reunion.host.awaiting(), "reunion restored another match");
  advance(reunion.host, 0);

  // Without its player, a town passes to its council for good.
  Match alone;
  check(alone.host.host(0, true), "cannot open the last session");
  alone.host.await(live.host.settings);
  check(!alone.host.restoreTown(files.lan) && alone.host.restoreTown(files.lan, true), "missing player not replaced");
  while (alone.host.restoring())
    alone.host.update(0.);
  check(alone.host.world && alone.host.world->digest() == server.digest, "restored without the player's past");
  alone.host.pause(false);
  advance(alone.host, 5);
  check(alone.host.world->config.slots[1].seat == Seat::Normal && alone.host.save(files.town), "council did not step in");
  std::printf("Restored host and guest at tick %d with separate household accounts.\n",
              back.host.world->tick);
}
} // namespace

int main() try {
  Files files;
  local(files);
  control(files);
  muster(files);
  network(files);
} catch (const std::exception &e) {
  std::fprintf(stderr, "Town save failed: %s\n", e.what());
  return 1;
}
