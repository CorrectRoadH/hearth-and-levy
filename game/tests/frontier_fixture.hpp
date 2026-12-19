#pragma once
#include "town/view.hpp"
#include <charconv>
#include <stdexcept>

namespace frontier_test {
using namespace battle::rts;
using enum Kind;

inline void check(bool ok, const char *message) {
  if (!ok)
    throw std::runtime_error(message);
}

inline Settings frontier(int count, uint32_t seed) {
  Settings settings;
  settings.map = Map::Frontier;
  settings.seed = seed;
  settings.limit = 200;
  for (int i = 0; i < count; ++i) {
    settings.slots[i].seat = Seat::Human;
    settings.slots[i].team = i % 2;
  }
  return settings;
}

inline void issue(Community &host, int player, const Command &order) {
  auto error = host.request(player, order);
  check(error.empty(), error.c_str());
}

struct Training {
  Kind role = Worker;
  int wage = 0, earned = 0, expected = 0, firstPay = 0;
};

struct Service {
  std::vector<Training> people;
  int forged = 0, ore = 0, timber = 0, trained = 0, serving = 0, engaged = 0;
  bool paid = false;
  void inspect(const World &w, const TownView &t) {
    people.resize(w.objects.size());
    serving = engaged = 0;
    for (auto &r : t.adults) {
      const auto &u = w.objects[r.id];
      auto &record = people[r.id];
      const auto &a = r.agreement;
      // The last tick of the staffed shift precedes the role change. No
      // dependence on the size of the rolling household history.
      if (u.inside && u.inside == r.workplace && a.active() && a.progress + 1 == a.quota) {
        auto site = w.objects[r.workplace].kind;
        if (r.job == Job::Smith) {
          check(site == Forge && a.ore == 4 && a.wood == 2, "unfunded smith");
          ++forged;
          ore += a.ore;
          timber += a.wood;
        }
        if (a.kit) {
          const bool bow = r.job == Job::Archer;
          check(u.kind == Worker && site == (bow ? Range : Barracks) && a.publicWork() &&
                    a.wood == (bow ? 6 : 0) && (a.coins > 0 || a.meals > 0),
                "unfunded training");
          timber += a.wood;
          record = {bow ? Bowman : Guard, a.coins, r.earned, w.tick + 1};
        }
      }
      if (!military(u.kind)) {
        if (!a.kit)
          record = {};
        continue;
      }
      ++serving;
      if (u.enemy) {
        check(w.enemy(u.owner, w.objects[u.enemy].owner), "allied combat target");
        ++engaged;
      }
      check(record.role == u.kind && r.nextPay && r.earned >= record.earned + record.wage,
            "soldier bypassed training or initial pay");
      if (!record.firstPay) {
        check(record.expected == w.tick && jobAllowed(r.job, u.appearance), "improper promotion");
        record.firstPay = r.nextPay;
        ++trained;
      }
      paid |= !r.unpaidSince && r.nextPay > record.firstPay;
    }
  }
};

struct Guest {
  explicit Guest(const Settings &options) : w(options, [](World &replica) { replica.managed = true; }) {}
  World w;
  TownView ledger;
  wire::Bytes pending;
  size_t peak = 0;

  void verify(const World &source, const TownView &t, int player) {
    auto bytes = snapshot(source, t, player).data;
    check(bytes.size() <= viewLimit, "large Frontier view exceeds transport budget");
    peak = std::max(peak, bytes.size());
    int views = 0;
    try {
      sendView(bytes, [&](const wire::Bytes &frame) {
        wire::Reader r(frame);
        views += receiveViewFrame(r, pending, w, ledger, player);
      });
    } catch (const wire::Error &) {
      throw std::runtime_error("invalid Frontier snapshot at tick " + std::to_string(source.tick) +
                               " for seat " + std::to_string(player));
    }
    check(views == 1 && pending.empty() && w.tick == source.tick, "incomplete Frontier update");
    check(ledger.war == t.war && ledger.families == t.families && ledger.adults == t.adults &&
              ledger.homes == t.homes,
          "Frontier ledger changed in transit");
    check(w.sides[player].stock == source.sides[player].stock &&
              w.sides[player].ore == source.sides[player].ore && ledger.armour == t.armour,
          "Frontier stock changed in transit");
    for (int id : w.actors) {
      const auto &u = w.objects[id];
      if (u.owner != player)
        check(!ledger.find(id) && !u.inside && !u.load && source.sight[player].at(u.p) == 2,
              "foreign data leaked");
    }
  }
};

inline void enlist(Community &host, int player) {
  issue(host, player, {Verb::WatchPlan, int(WatchRule::Guards), 14});
  issue(host, player, {Verb::WatchPlan, int(WatchRule::Archers), 7});
  for (auto role : {Job::Watch, Job::Archer, Job::Smith})
    issue(host, player, {Verb::Pledge, int(role), 1});
  issue(host, player, {Verb::Reserve, int(Resource::Kit), 6});
}

inline uint32_t number(std::string_view arg) {
  uint32_t value = 0;
  auto end = arg.data() + arg.size();
  auto result = std::from_chars(arg.data(), end, value);
  check(result.ptr == end && result.ec == std::errc{}, "invalid seed or duration");
  return value;
}
} // namespace frontier_test
