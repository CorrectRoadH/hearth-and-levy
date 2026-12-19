#pragma once
#include "town/view.hpp"
#include "town/armoury.hpp"
#include "town/personal.hpp"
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
  EquipmentIssue draw;
};

// Before battle, every article issued, waiting at a shop, or packed for an
// export is still owned somewhere. An import enters stock on delivery.
inline Inventory articles(const World &w, const TownView &t) {
  auto result = t.armoury;
  for (auto g : militaryGoods) {
    for (const auto &r : t.adults) {
      const auto &a = r.agreement;
      result[g] += r.possessions[g] + (r.equipped.pieces.has(g) || a.issue.pieces.has(g));
      if (r.job == Job::Trade && a.good == g &&
          (a.stage == Delivery::Export || (a.stage == Delivery::Returning && w.objects[r.id].cargo == Resource::Gold)))
        result[g] += a.quota;
      if (r.visit.active() && r.visit.good == g && r.visit.action != Allocation::Repay)
        result[g] += r.visit.quantity;
    }
    for (const auto &chest : t.homes)
      result[g] += chest.stock[g];
    for (const auto &family : t.families)
      result[g] += family.inheritance[g];
  }
  return result;
}

struct Service {
  std::vector<Training> people;
  Inventory made, netImports;
  int forged = 0, ore = 0, timber = 0, trained = 0, serving = 0, engaged = 0;
  bool paid = false;
  void inspect(const World &w, const TownView &t) {
    people.resize(w.objects.size());
    serving = engaged = 0;
    for (const auto &line : t.history) {
      if (line.tick != w.tick || !armament(line.good))
        continue;
      if (line.reason == Entry::Imported)
        netImports[line.good] += line.quantity;
      if (line.reason == Entry::Exported)
        netImports[line.good] -= line.quantity;
    }
    for (auto &r : t.adults) {
      const auto &u = w.objects[r.id];
      check(r.pocket >= 0 && r.debt >= 0, "negative individual savings or debt");
      auto &record = people[r.id];
      const auto &a = r.agreement;
      // The last tick of the staffed shift precedes the role change. No
      // dependence on the size of the rolling household history.
      if (u.inside && u.inside == r.workplace && a.active() && a.progress + 1 == a.quota) {
        auto site = w.objects[r.workplace].kind;
        if (r.job == Job::Smith && !isLesson(r)) {
          const auto *recipe = armRecipe(a.good);
          check((site == Forge || (site == Range && a.good == Resource::Bow)) && recipe && a.ore == recipe->ore && a.wood == recipe->wood,
                "unfunded smith");
          ++forged;
          ++made[a.good];
          ore += a.ore;
          timber += a.wood;
        }
        if (a.training()) {
          const bool bow = r.job == Job::Archer;
          const auto role = bow ? Bowman : a.good == Resource::WarSpear ? Spear : Guard;
          const bool kit = a.issue.valid() && a.issue.pieces.weapon == a.good && weapon(a.good) &&
                           bow == (a.good == Resource::Bow);
          check(u.kind == Worker && site == (bow ? Range : Barracks) && a.publicWork() && kit &&
                    !a.wood && !a.ore && (a.coins > 0 || a.meals > 0),
                "unfunded training");
          record = {role, a.coins, r.earned, w.tick + 1, 0, a.issue};
        }
      }
      if (!military(u.kind)) {
        if (!a.training())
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
        check(record.expected == w.tick && jobAllowed(r.job, u.appearance) && r.equipped == record.draw &&
                  u.arms == record.draw.pieces, "improper promotion or changed equipment");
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
              w.sides[player].ore == source.sides[player].ore && ledger.armoury == t.armoury,
          "Frontier stock changed in transit");
    for (int id : w.actors) {
      const auto &u = w.objects[id];
      check(u.arms == source.objects[id].arms, "visible equipment changed in transit");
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
  issue(host, player, {Verb::Reserve, int(Resource::Sword), 6});
}

inline uint32_t number(std::string_view arg) {
  uint32_t value = 0;
  auto end = arg.data() + arg.size();
  auto result = std::from_chars(arg.data(), end, value);
  check(result.ptr == end && result.ec == std::errc{}, "invalid seed or duration");
  return value;
}
} // namespace frontier_test
