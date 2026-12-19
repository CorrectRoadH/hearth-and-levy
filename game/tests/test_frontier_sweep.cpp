// test_frontier_sweep [cases [seconds [workers [firstCase]]]]
// Example: test_frontier_sweep 128 900 8
// Each seed gets a normal match and a matched, well-supplied control.
// Redirect stdout for CSV. Stderr reports summaries and failed invariants.
#include "frontier_fixture.hpp"
#include <atomic>
#include <cstdio>
#include <iostream>
#include <memory>
#include <thread>

using namespace frontier_test;
namespace {
struct Profile {
  const char *label;
  int seats;
  bool teams, bots, enlistWatch;
  WarOrder policy;
  bool appoint = false, automatic = true;
};
// Seven profiles rotate independently of the alternating forest/mining seat.
constexpr Profile profiles[]{{"default", 2, false, true, false, WarOrder::Consult},
                             {"allied_watch", 4, true, false, true, WarOrder::Delegate},
                             {"three_markets", 3, false, true, false, WarOrder::Delegate, true},
                             {"four_rivals", 4, false, true, false, WarOrder::Consult, true},
                             {"duel_closed", 2, false, false, false, WarOrder::Delegate, false, false},
                             {"allied_defence", 3, true, true, false, WarOrder::Defend, true},
                             {"allied_trade", 4, true, false, false, WarOrder::Delegate, true}};
struct Case {
  uint32_t index;
  int seconds;
  bool abundant;
  uint32_t seed() const { return 913u + index; }
  const Profile &profile() const { return profiles[index % std::size(profiles)]; }
  Settings settings() const {
    auto &p = profile();
    auto s = frontier(p.seats, seed());
    for (int i = 0; i < p.seats; i++) {
      if (!p.teams)
        s.slots[i].team = i;
      if (i && p.bots)
        s.slots[i].seat = Seat::Normal;
    }
    return s;
  }
  void configure(Community &host, const Settings &settings) const {
    auto &p = profile();
    for (int i = 0; i < p.seats; ++i) {
      if (settings.slots[i].bot())
        continue;
      if (p.policy != WarOrder::Consult)
        issue(host, i, {Verb::War, int(p.policy)});
      if (p.enlistWatch)
        enlist(host, i);
      if (!p.automatic)
        issue(host, i, {Verb::TradePolicy, 0});
      if (!p.appoint)
        continue;
      int mode = (index + i) % int(TradePolicy::Count);
      issue(host, i, {Verb::TradeOffice, int(TradeOrder::Appoint), host.view(i).adults[1].id});
      issue(host, i, {Verb::TradeOffice, int(TradeOrder::Domestic), mode});
      issue(host, i, {Verb::TradeOffice, int(TradeOrder::Foreign), (mode + 1) % int(TradePolicy::Count)});
    }
  }
};

struct Stats {
  int seconds = 0, firstWar = -1, wars = 0, peakForce = 0, peakSoldiers = 0, peakEngaged = 0,
      peakResidents = 0, capSeats = 0;
  int trained = 0, forged = 0, ore = 0, timber = 0, losses = 0, trips = 0, recovered = 0;
  int seizures = 0, treaties = 0, empty = 0, lossesAtWar = 0, withdrawal = 0, treatyGoods = 0;
  int townSeconds = 0, shortageSeconds = 0, hungerSeconds = 0, hungerStreak = 0, foodStreak = 0,
      woodStreak = 0;
  int endingHungry = 0, homes = 0;
  size_t maxView = 0;
  std::array<int, warGoods.size()> causes{};
  uint64_t digest = 0;
  std::string failure;
};
struct Town {
  Service service;
  Guest observer;
  int founders = 0, wars = 0, delivered = 0, food = 0, wood = 0, hunger = 0;
  bool atCap = false;
  WarStage stage = WarStage::Peace;
  explicit Town(const Settings &s) : observer(s) {}

  void inspect(const World &w, const TownView &t, int seat, Stats &stats) {
    auto &c = t.war;
    auto &side = w.sides[seat];
    bool declaration = c.declarations > wars;
    if (declaration || stats.seconds % 30 == 0 || w.finished())
      observer.verify(w, t, seat);
    if (side.defeated >= 0)
      return;
    ++stats.townSeconds;
    check(side.population == int(t.adults.size()), "payroll and population differ");
    check(side.ore >= 0 && std::ranges::all_of(militaryGoods, [&](auto g) { return t.armoury[g] >= 0; }) &&
              t.heldMeals >= 0 && t.heldCoins >= 0,
          "negative public balance or escrow");
    for (int n : side.stock)
      check(n >= 0, "negative public stock");
    for (auto g : goods)
      check(t.balance(side, g) >= 0, "negative merchandise");
    int heads = side.population, hungry = 0;
    for (auto &f : t.families) {
      heads += int(f.children.size());
      hungry += f.hunger > 0;
      check(f.coins >= 0 && f.held >= 0 && f.clothingHeld >= 0 && f.pantry >= 0 && f.firewood >= 0,
            "negative household balance");
    }
    check(heads <= w.config.limit, "population exceeded agreed cap");
    stats.peakResidents = std::max(stats.peakResidents, heads);
    atCap |= heads == w.config.limit;
    auto streak = [](int &run, int &longest, bool present) {
      run = present ? run + 1 : 0;
      longest = std::max(longest, run);
    };
    bool majority = hungry * 2 > int(t.families.size());
    stats.hungerSeconds += majority;
    streak(hunger, stats.hungerStreak, majority);
    streak(food, stats.foodStreak, !side.stock[0]);
    streak(wood, stats.woodStreak, !side.stock[1]);
    stats.shortageSeconds +=
        std::ranges::any_of(c.demand, [](const WarDemand &d) { return d.shortage() > 0; });
    int unloaded = std::max(0, c.delivered - delivered);
    stats.recovered += unloaded;
    if (c.outcome == WarOutcome::Treaty)
      stats.treatyGoods += unloaded;
    if (c.stage == WarStage::Collect)
      check(c.pledged > 0 && c.pledged <= WarCouncil::termsLimit && c.away <= 2 && !c.carried,
            "invalid settlement cargo");
    if (c.stage == WarStage::Recover && stage != c.stage && c.sent >= WarCouncil::minimumForce) {
      stats.seizures += c.outcome == WarOutcome::Captured;
      stats.treaties += c.outcome == WarOutcome::Treaty;
      stats.empty += c.outcome == WarOutcome::Empty;
      stats.lossesAtWar += c.outcome == WarOutcome::Losses;
      stats.withdrawal += c.outcome == WarOutcome::Outnumbered;
    }
    stage = c.stage;
    delivered = c.delivered;
    if (c.declared()) {
      check(w.enemy(seat, c.rival) && w.sight[seat].at(c.objective) > 0, "allied or unobserved target");
      check(c.away <= c.sent && c.delivered + c.carried <= WarCouncil::carryLimit * c.sent,
            "expedition capacity exceeded");
    }
    if (!declaration)
      return;
    check(c.declarations == wars + 1 && c.declared() && c.policy == WarPolicy::Delegate,
          "unapproved declaration");
    check(c.cause() && c.cause()->majority(int(t.families.size())),
          "declaration without shortage or majority");
    check(c.sent >= c.minimum && c.sent <= service.serving && c.reserve <= c.ready,
          "untrained force, insufficient strength or lost home reserve");
    ++wars;
    ++stats.wars;
    ++stats.causes[warIndex(c.reason)];
    stats.peakForce = std::max(stats.peakForce, c.sent);
    if (stats.firstWar < 0)
      stats.firstWar = stats.seconds;
  }
};

void run(Case which, Stats &stats) {
  int seat = -1, tick = 0;
  try {
    auto options = which.settings();
    World w(options, Community::found);
    auto count = options.count();
    if (which.abundant) {
      // One finite grant at founding, scaled to the simulated duration.
      // The same population, map, equipment, gold and trade post remain.
      int provision = 2048 * (1 + which.seconds * tickRate / Community::day);
      for (int i = 0; i < count; ++i) {
        auto &side = w.sides[i];
        for (int slot : {0, 1, 2})
          side.stock[slot] += provision;
        side.ore += provision;
      }
    }
    Community host(w);
    which.configure(host, options);
    std::array<std::unique_ptr<Town>, players> towns;
    for (int i = 0; i < count; ++i) {
      towns[i] = std::make_unique<Town>(options);
      towns[i]->founders = int(host.view(i).adults.size());
    }
    for (tick = 1; tick <= which.seconds * tickRate && !w.finished(); ++tick) {
      host.step();
      check(w.tick == tick, "missed simulation tick");
      stats.seconds = tick / tickRate;
      int soldiers = 0, engaged = 0;
      for (seat = 0; seat < count; ++seat) {
        auto &town = *towns[seat];
        auto &t = host.view(seat);
        town.service.inspect(w, t);
        soldiers += town.service.serving;
        engaged += town.service.engaged;
        if (tick % tickRate == 0 || w.finished())
          town.inspect(w, t, seat, stats);
      }
      for (int n : host.exchange().stock.amounts)
        check(n >= 0, "negative trading post inventory");
      stats.peakSoldiers = std::max(stats.peakSoldiers, soldiers);
      stats.peakEngaged = std::max(stats.peakEngaged, engaged);
    }
    stats.digest = w.digest();
    for (seat = 0; seat < count; ++seat) {
      auto &town = *towns[seat];
      auto &t = host.view(seat);
      town.observer.verify(w, t, seat);
      stats.maxView = std::max(stats.maxView, town.observer.peak);
      stats.trained += town.service.trained;
      stats.forged += town.service.forged;
      stats.timber += town.service.timber;
      stats.ore += town.service.ore;
      stats.capSeats += town.atCap;
      stats.losses += town.founders + t.adultsGrown - int(t.adults.size());
      stats.trips += w.sides[seat].trips;
      stats.homes += int(t.families.size());
      stats.endingHungry += int(std::ranges::count_if(t.families, [](auto &f) { return f.hunger > 0; }));
    }
  } catch (const std::exception &error) {
    stats.failure = "tick " + std::to_string(tick) + " seat " + std::to_string(seat) + " " + error.what();
  }
}
constexpr const char *condition(bool abundant) {
  return abundant ? "abundant" : "normal";
}
struct Summary {
  int runs = 0, battles = 0, wars = 0, starved = 0, cap = 0, peakForce = 0, peakEngaged = 0;
  int64_t losses = 0, trips = 0, trained = 0, shortages = 0, sampled = 0;
  int64_t seizures = 0, treaties = 0, recovered = 0, treatyGoods = 0, empty = 0, lossesAtWar = 0,
          withdrawal = 0;
  std::array<int, warGoods.size()> causes{};
  size_t bytes = 0;
  void add(const Stats &s) {
    ++runs;
    battles += s.wars > 0;
    wars += s.wars;
    trained += s.trained;
    seizures += s.seizures;
    treaties += s.treaties;
    empty += s.empty;
    lossesAtWar += s.lossesAtWar;
    withdrawal += s.withdrawal;
    recovered += s.recovered;
    treatyGoods += s.treatyGoods;
    trips += s.trips;
    cap += s.capSeats;
    losses += s.losses;
    starved += s.hungerStreak >= Community::day / tickRate;
    shortages += s.shortageSeconds;
    sampled += s.townSeconds;
    peakForce = std::max(peakForce, s.peakForce);
    peakEngaged = std::max(peakEngaged, s.peakEngaged);
    bytes = std::max(bytes, s.maxView);
    for (size_t i = 0; i < causes.size(); ++i)
      causes[i] += s.causes[i];
  }
  void print(bool abundant) const {
    std::cerr << condition(abundant) << "  " << battles << '/' << runs << " matches with declarations, "
              << wars << " total";
    for (size_t i = 0; i < causes.size(); ++i)
      std::cerr << "  " << name(warGoods[i]) << ' ' << causes[i];
    std::cerr << "\n  " << trained << " trained, " << peakForce << " largest force, " << peakEngaged
              << " peak engaged, " << losses << " residents lost, " << trips << " cart trips"
              << "\n  " << seizures << " successful raids, " << treaties << " settled, " << empty
              << " empty, " << lossesAtWar << " repelled, " << withdrawal << " withdrew when outnumbered, "
              << recovered << " goods returned (" << treatyGoods << " by agreement)"
              << "\n  shortages in " << shortages << '/' << sampled << " town-seconds, " << starved
              << " matches with majority hunger for a full day, " << cap << " seats reached cap, " << bytes
              << " peak sampled view bytes\n";
  }
};
void row(Case which, const Stats &s) {
  std::cout << which.index << ',' << which.seed() << ',' << which.profile().label << ','
            << which.profile().seats << ',' << condition(which.abundant) << ',' << s.seconds << ','
            << s.wars << ',' << s.firstWar;
  for (int n : s.causes)
    std::cout << ',' << n;
  std::cout << ',' << s.trained << ',' << s.forged << ',' << s.ore << ',' << s.timber << ',' << s.peakForce
            << ',' << s.peakSoldiers << ',' << s.peakEngaged << ',' << s.losses << ',' << s.trips << ','
            << s.recovered << ',' << s.seizures << ',' << s.treaties << ',' << s.treatyGoods << ','
            << s.empty << ',' << s.lossesAtWar << ',' << s.withdrawal << ',' << s.peakResidents << ','
            << s.capSeats << ',' << s.townSeconds << ',' << s.shortageSeconds << ',' << s.hungerSeconds
            << ',' << s.hungerStreak << ',' << s.foodStreak << ',' << s.woodStreak << ',' << s.endingHungry
            << ',' << s.homes << ',' << s.maxView << ',' << s.digest << ','
            << (s.failure.empty() ? "ok" : "failed") << '\n';
}
} // namespace
int main(int argc, char **argv) try {
  auto cases = argc > 1 ? number(argv[1]) : 2u;
  auto seconds = argc > 2 ? number(argv[2]) : 480u;
  auto workers = argc > 3 ? number(argv[3]) : 2u;
  auto first = argc > 4 ? number(argv[4]) : 0u;
  check(argc <= 5 && cases > 0 && cases <= 4096 && seconds > 0 && seconds <= 21600 && workers > 0 &&
            workers <= 8 && first <= UINT32_MAX - cases - 913u,
        "test_frontier_sweep [1..4096 cases [1..21600 seconds [1..8 workers [firstCase]]]]");
  std::vector<Stats> runs(2 * cases);
  std::atomic<uint32_t> next = 0;
  {
    // A worker owns both complete worlds for one pair in succession. There
    // is no shared RNG, ledger or market. Only the index allocator is shared.
    std::vector<std::jthread> pool;
    for (uint32_t i = 0; i < std::min(workers, cases); ++i)
      pool.emplace_back([&] {
        for (auto index = next.fetch_add(1); index < cases; index = next.fetch_add(1))
          for (int variant = 0; variant < 2; ++variant)
            run({first + index, int(seconds), bool(variant)}, runs[2 * index + variant]);
      });
  }
  std::array<Summary, 2> totals;
  int failed = 0;
  std::cout
      << "case,seed,profile,seats,supply,seconds,declarations,first_war_s,food_wars,wood_wars,stone_wars,"
         "ore_wars,"
         "trained,forged,smith_ore,smith_wood,largest_force,peak_soldiers,peak_engaged,residents_lost,"
         "trips,recovered,successful_raids,settled,settled_goods,empty_store,repelled,outnumbered,"
         "peak_seat_pop,seats_at_cap,town_s,shortage_town_s,majority_hunger_town_s,max_majority_hunger_s,"
         "max_empty_food_s,max_empty_wood_s,hungry_end,families_end,peak_sampled_bytes,digest,status\n";
  for (uint32_t index = 0; index < cases; ++index)
    for (int variant = 0; variant < 2; ++variant) {
      auto &s = runs[index * 2 + variant];
      Case which{first + index, int(seconds), bool(variant)};
      row(which, s);
      if (s.failure.empty())
        totals[variant].add(s);
      else {
        ++failed;
        std::cerr << "case " << which.index << " seed " << which.seed() << ' ' << condition(which.abundant)
                  << "  " << s.failure << '\n';
      }
    }
  totals[0].print(false);
  totals[1].print(true);
  if (failed)
    std::cerr << failed << " simulation(s) failed\n";
  return failed != 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
