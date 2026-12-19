// test_civic_policies [days [seeds [first_seed [--tax RATE]]]]
// e.g. test_civic_policies 5 8 912 --tax 10 holds tax fixed across all four policies.
// Each policy gets the same two human Frontier seats with ordinary markets,
// starting inventories and watch. The only orders appoint a local adult and
// set town 0's policy. Both councils keep control of declarations of war.
#include "frontier_fixture.hpp"
#include "town_fixture.hpp"
#include <cstdio>
#include <string>

using namespace frontier_test;
namespace {
struct Policy {
  const char *name;
  LeadershipStyle style;
  int tax;
  Penalty penalty = Penalty::Warning;
};
constexpr Policy policies[]{{"Persuade", LeadershipStyle::Persuade, 0},
                            {"Reward", LeadershipStyle::Reward, 10},
                            {"Compel fine", LeadershipStyle::Compel, 30, Penalty::Fine},
                            {"Compel duty", LeadershipStyle::Compel, 30, Penalty::Duty},
                            {"Entrust", LeadershipStyle::Entrust, 20}};
constexpr const char *goals[]{"Auto", "Food", "Housing", "Defence", "Trade"};

int appoint(Community &host, const Policy &p) {
  const auto &town = host.view(0);
  auto send = [&](LeadershipOrder action, int value) {
    Command cmd{Verb::Leadership, int(action), value};
    cmd.serial = town.leader.serial;
    issue(host, 0, cmd);
  };
  check(!town.adults.empty() && !town.leader.resident, "expected an ungoverned town");
  int leader = town.adults.front().id;
  send(LeadershipOrder::Appoint, leader);
  if (p.style != town.leader.style)
    send(LeadershipOrder::Style, int(p.style));
  if (p.tax)
    send(LeadershipOrder::Tax, p.tax);
  if (p.penalty != town.leader.penalty)
    send(LeadershipOrder::Penalty, int(p.penalty));
  return leader;
}

struct Accounts {
  int earned = 0, protectedCoins = 0, taxes = 0, taxDays = 0;
  int assessed = 0, priorRate = 0;
  int shifts = 0, staffSeconds = 0, paidWatchSeconds = 0;
  int hungry = 0, peakHunger = 0, dutiesServed = 0, outstanding = 0, refused = 0;

  // Count the actual money trail instead of relying on the short HUD log.
  // Every hundredth earned at a fixed rate is either still pending, paid to
  // the treasury or forgiven at collection to protect a household.
  void inspect(const World &w, const TownView &t, const Policy &p) {
    const auto &l = t.leader;
    int pay = 0, held = t.errand.reserved(), meals = 0, staff = 0, paid = 0;
    for (const auto &r : t.adults) {
      const auto &a = r.agreement;
      pay += r.earned;
      if (a.publicWork()) {
        held += a.coins + a.premium;
        meals += a.meals;
        ++staff;
        shifts += a.begin == w.tick;
      }
      paid += military(w.objects[r.id].kind) && !r.unpaidSince;
    }
    check(held == t.heldCoins && meals == t.heldMeals, "pay escrow disagrees with contracts");
    int pending = 0, waived = 0, duties = 0, supporters = 0, trust = 0;
    hungry = 0;
    for (const auto &f : t.families) {
      check(f.coins >= 0 && f.civic.levy >= 0 && f.civic.trust >= 0 && f.civic.trust <= 100,
            "invalid family balance or trust");
      pending += f.civic.levy;
      waived += f.civic.waived;
      trust += f.civic.trust;
      supporters += f.civic.trust >= 50;
      duties += f.civic.duty;
      hungry += f.hunger > 0;
    }
    // A rate can change at collection. Wages paid on either side
    // of the review keep the rate in force when the coins changed hands.
    const int bill = 100 * (l.taxes + waived) + pending;
    const int income = pay - earned;
    const int before = w.tick > 1 ? priorRate : l.rate();
    check(l.rate() <= p.tax && l.rate() >= 0 && l.rate() % 5 == 0 && l.budget.bonus <= l.reward,
          "leader exceeded the town limits");
    check(before == l.rate() || !(w.tick % Community::day), "tax changed between collections");
    check(income >= 0 && bill - assessed >= income * std::min(before, l.rate()) &&
              bill - assessed <= income * std::max(before, l.rate()),
          "unaccounted wage tax");
    check(p.style == LeadershipStyle::Entrust ? l.entrusted() : bill == pay * p.tax,
          "fixed rate was changed by the leader");
    assessed = bill;
    priorRate = l.rate();
    check(l.taxes >= taxes && waived >= protectedCoins, "collections ran backwards");
    if (w.tick % Community::day) {
      check(l.taxes == taxes && waived == protectedCoins, "levy changed before collection");
    } else {
      taxDays += l.taxes > taxes;
      check(!t.families.empty() && l.trust == trust / int(t.families.size()) && l.supporters == supporters,
            "household opinions disagree with council");
    }
    if (p.penalty == Penalty::Duty) {
      check(duties <= outstanding + l.refusals - refused, "duty issued without a refusal");
      dutiesServed += outstanding + l.refusals - refused - duties;
    } else
      check(!duties, "extra work under the wrong penalty");
    if (w.tick % tickRate == 0) {
      check(l.duties == duties, "council duties disagree with households");
      staffSeconds += staff;
      paidWatchSeconds += paid;
      peakHunger = std::max(peakHunger, hungry);
    }
    earned = pay;
    taxes = l.taxes;
    protectedCoins = waived;
    outstanding = duties;
    refused = l.refusals;
  }
};

struct Evidence {
  int reward = 0, fines = 0, service = 0, complete = 0;
};

// Hold the approach fixed for a separate one-day comparison. A trust
// difference between Compel and Persuade alone cannot isolate the tax.
void watchPay(const Settings &settings) {
  World untaxed(settings, Community::found), taxed(settings, Community::found);
  Community exempt(untaxed), host(taxed);
  auto policy = policies[0];
  appoint(exempt, policy);
  policy.tax = 30;
  appoint(host, policy);
  const auto &town = host.view(0);
  const auto &other = exempt.view(0);
  std::vector<int> last(taxed.objects.size(), -Community::day), repeated;
  std::vector<std::pair<int, int>> due;
  for (int tick = 1; tick <= Community::day; ++tick) {
    due.clear();
    for (const auto &r : town.adults)
      if (r.nextPay == tick && military(taxed.objects[r.id].kind))
        due.emplace_back(r.id, r.earned);
    exempt.step();
    host.step();
    for (const auto &[id, previous] : due) {
      const auto *r = town.find(id);
      if (!r || r->earned <= previous)
        continue;
      if (last[id] + Community::day / 4 == tick)
        repeated.push_back(town.families[r->family].id);
      last[id] = tick;
    }
    if (tick < Community::day)
      check(!town.leader.taxes && town.leader.trust == other.leader.trust, "tax applied before payday");
  }
  check(town.leader.taxes > 0 && !other.leader.taxes, "watch comparison did not collect tax");
  check(std::ranges::any_of(repeated,
                            [&](int family) {
                              const auto *payer = town.household(family);
                              const auto *comparison = other.household(family);
                              return payer && comparison && payer->civic.trust < comparison->civic.trust;
                            }),
        "a high tax on consecutive watch wages had no household trust cost");
}

void run(const Settings &settings, int days, const Policy &p, uint64_t &start, Evidence &evidence,
         bool regression) {
  World w(settings, Community::found);
  Community host(w);
  if (!start)
    start = w.digest();
  check(start == w.digest(), "policies received different openings");
  const auto &town = host.view(0);
  const auto &l = town.leader;
  const int cash = town_test::coins(w, host);
  const int treasury = w.sides[0].stock[3];
  int leader = appoint(host, p);
  Guest observer(settings);
  Accounts books;
  std::string history;
  for (int day = 1; day <= days; ++day) {
    const auto goal = l.current;
    const int target = l.target, reached = l.completed;
    check(goal != TownGoal::Auto && target > 0, "no concrete daily goal");
    int progress = 0;
    for (int tick = 0; tick < Community::day; ++tick) {
      progress = l.progress;
      host.step();
      check(!w.finished() && l.resident == leader && l.goal == TownGoal::Auto && l.style == p.style &&
                l.tax == p.tax && l.penalty == p.penalty,
            "unexpected change of leadership");
      check(town_test::coins(w, host) == cash && w.sides[0].stock[3] >= 0,
            "coins created, lost or overdrawn");
      books.inspect(w, town, p);
    }
    check(l.completed == reached || l.completed == reached + 1, "multiple completions in one day");
    if (l.completed > reached)
      progress = target;
    history += (history.empty() ? "" : " / ") + std::string(goals[int(goal)]) + " " +
               std::to_string(progress) + "/" + std::to_string(target);
    observer.verify(w, town, 0);
    check(observer.ledger.leader == l && !observer.w.sides[1].stock[3] && !host.view(1).leader.resident,
          "leadership crossed player views");
  }
  if (regression) {
    check(books.earned > 0 && books.shifts > 0 && books.paidWatchSeconds > 0, "no paid economy or watch");
    check(p.tax ? (p.style == LeadershipStyle::Entrust || books.taxDays >= 2) : !l.taxes,
          "expected repeated collection at a nonzero rate");
  }
  check(p.style == LeadershipStyle::Reward || p.style == LeadershipStyle::Entrust || !l.bonuses,
        "unexpected premiums");
  check(p.style == LeadershipStyle::Compel || !l.refusals, "involuntary work in voluntary town");
  check(l.fines <= 2 * l.refusals && (p.penalty == Penalty::Fine || !l.fines), "invalid fines");
  evidence.reward += l.bonuses;
  evidence.fines += l.fines;
  evidence.service += books.dutiesServed;
  evidence.complete += l.completed;
  const double seconds = double(w.tick) / tickRate;
  std::printf("%u,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%zu,%d,%.2f,%.2f,%d,%d,%d,%d,%.3f,%d,%s\n",
              settings.seed, p.name, p.tax, treasury, w.sides[0].stock[3], books.earned, l.taxes,
              books.taxDays, books.protectedCoins, l.bonuses, l.fines, l.refusals, books.dutiesServed,
              l.duties, l.trust, l.supporters, town.families.size(), books.shifts,
              books.staffSeconds / seconds, books.paidWatchSeconds / seconds, books.peakHunger,
              books.hungry, l.completed, days, books.earned ? double(books.assessed) / books.earned : 0.,
              l.rate(), history.c_str());
}
} // namespace

int main(int argc, char **argv) try {
  const bool regression = argc == 1;
  const bool matched = argc == 6 && std::string_view(argv[4]) == "--tax";
  check(argc <= 4 || matched, "test_civic_policies [days [seeds [first_seed [--tax RATE]]]]");
  const auto days = argc >= 2 ? number(argv[1]) : 3u;
  const auto count = argc >= 3 ? number(argv[2]) : 2u;
  const auto first = argc >= 4 ? number(argv[3]) : 912u;
  const auto rate = matched ? number(argv[5]) : 0u;
  check(rate <= 40 && rate % 5 == 0, "choose tax from 0 to 40 in steps of five");
  check(days >= 1 && days <= 30 && count >= 1 && count <= 128, "choose 1-30 days and 1-128 seeds");
  check(first <= UINT32_MAX - (count - 1), "last seed exceeds the map range");
  // A short custom sample may have no refusals or completed goals. It must
  // still reconcile income, levies and stock and pass the private view checks.
  if (regression)
    watchPay(frontier(2, first));
  std::puts("seed,policy,tax_cap_pct,treasury_start,treasury_end,earned,tax_paid,tax_days,tax_protected,"
            "bonuses,fines,"
            "refusals,duties_served,duties_owed,trust_pct,supporters,homes,shifts,mean_civic_staff,"
            "mean_paid_watch,peak_hungry_homes,hungry_homes,goals_met,days,assessed_pct,closing_tax_pct,"
            "goal_progress");
  Evidence evidence;
  for (uint32_t i = 0; i < count; ++i) {
    const auto settings = frontier(2, first + i);
    uint64_t digest = 0;
    for (auto policy : policies) {
      if (matched)
        policy.tax = int(rate);
      try {
        run(settings, int(days), policy, digest, evidence, regression);
      } catch (const std::exception &e) {
        std::fprintf(stderr, "Seed %u, %s: %s\n", settings.seed, policy.name, e.what());
        return 1;
      }
    }
  }
  if (regression)
    check(evidence.reward && evidence.fines && evidence.service && evidence.complete,
          "no completed reward, fine, compulsory service or goal in the comparison");
} catch (const std::exception &e) {
  std::fprintf(stderr, "Civic comparison failed: %s\n", e.what());
  return 1;
}
