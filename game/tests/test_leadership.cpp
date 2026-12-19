#include "council_fixture.hpp"
using namespace council_test;

namespace {
using enum LeadershipOrder;

void mandate() {
  CouncilGame g;
  auto pick = g.leader(Appoint, g.id);
  check(!g.host.request(1, pick).empty(), "foreign appointment");
  auto bad = pick;
  bad.ids = {g.id};
  check(!g.host.request(0, bad).empty(), "group passed as officer");
  g.send(pick);
  check(!g.host.request(0, pick).empty(), "stale message replay");
  check(g.l.resident == g.id && g.l.active() && g.l.current != TownGoal::Auto, "automatic goal absent");
  g.mirror();
  for (auto [op, n] : {std::pair{Tax, 41}, std::pair{Tax, 17}, std::pair{Bonus, 0}, std::pair{Bonus, 6},
                       std::pair{Style, int(LeadershipStyle::Count)}, std::pair{Goal, 5},
                       std::pair{LeadershipOrder::Penalty, 3}}) {
    auto before = g.l;
    check(!g.host.request(0, g.leader(op, n)).empty() && g.l == before, "invalid policy changed state");
  }
  g.send(g.leader(Goal, int(TownGoal::Food)));
  g.send(g.leader(Style, int(LeadershipStyle::Reward)));
  g.send(g.leader(Bonus, 5));
  g.send(g.leader(Tax, 25));
  g.send(g.leader(LeadershipOrder::Penalty, int(battle::rts::Penalty::Duty)));
  check(g.l.reward == 5 && g.l.tax == 25 && g.l.current == TownGoal::Food &&
            g.l.penalty == battle::rts::Penalty::Duty,
        "accepted policy did not persist");
  auto occupation = g.r().choice;
  g.send(g.leader(Appoint, g.t.adults.back().id));
  check(g.r().choice == occupation, "appointment changed profession");
  g.mirror();
  g.w.objects[g.l.resident].hp = 0;
  g.step();
  check(!g.l.resident && !g.l.active() && g.l.until && !g.host.request(0, g.leader(Tax, 0)).empty(),
        "dead ruler retained authority");
  check(std::ranges::any_of(
            g.w.news,
            [](const Event &e) { return e.player == 0 && e.text.find("successor") != std::string::npos; }),
        "the town did not learn of its leader's death");
  g.mirror();
}

void promises() {
  CouncilGame g;
  g.step(7);
  g.side.stock[1] = 0;
  g.send(g.leader(Appoint, g.id));
  g.send(g.leader(Goal, int(TownGoal::Housing)));
  const int deadline = g.l.until;
  const int other = g.t.adults.back().id;
  g.send({Verb::Release, 0, 0, {}, {g.id}});
  g.until([&] { return g.l.progress > 0; }, 25);
  const auto progress = g.l.progress;
  g.send(g.leader(Appoint, other));
  check(g.l.progress == progress && g.l.until == deadline, "replacement erased delivered work");
  g.until([&] { return g.l.completed > 0; }, 45);
  int trust = g.l.trust;
  g.send(g.leader(Appoint, 0));
  check(!g.l.active() && g.l.until == deadline && g.l.progress == g.l.target, "vacancy erased promise");
  g.mirror();
  g.send(g.leader(Appoint, g.id));
  g.send(g.leader(Goal, int(TownGoal::Trade)));
  check(!g.l.active() && g.l.trust == trust && g.l.completed == 1 && g.l.until == deadline &&
            g.l.current == TownGoal::Housing,
        "multiple rewards for one day");
  g.mirror();
  g.step(deadline - g.w.tick - 1);
  check(!g.l.active() && g.l.completed == 1, "promise ended early");
  g.step();
  check(g.l.current == TownGoal::Trade && g.l.active() && g.l.until == deadline + Community::day &&
            g.l.completed == 1,
        "next goal did not begin at the off-second deadline");
  g.mirror();
}

int taxDay(bool dismiss) {
  CouncilGame g;
  g.send(g.leader(Appoint, g.id));
  g.send(g.leader(Goal, int(TownGoal::Trade)));
  g.send(g.leader(Tax, 40));
  auto &t = const_cast<TownView &>(g.t);
  g.side.stock[3] -= 25;
  t.pay(*t.find(g.id), 25);
  g.w.tick = Community::day - 1;
  if (dismiss)
    g.send(g.leader(Appoint, 0));
  else
    g.send(g.leader(Appoint, g.t.adults.back().id));
  check(g.l.until == Community::day, "moved deadline on the final tick");
  g.step();
  check(g.l.taxes == 10 && !g.l.completed && g.family().civic.trust < 60,
        "vacant council escaped tax or failure");
  if (dismiss) {
    check(!g.l.until && !g.l.active(), "permanent obligation without an incumbent");
    g.send(g.leader(Appoint, g.id));
  }
  g.mirror();
  return g.family().civic.trust;
}

void defenceRecruitment() {
  auto settings = config();
  settings.map = Map::Frontier;
  settings.limit = 200;
  settings.seed = 913;
  World w(settings, Community::found);
  Community host(w);
  const auto &t = host.view(0);
  auto send = [&](LeadershipOrder action, int value) {
    Command c{Verb::Leadership, int(action), value};
    c.serial = t.leader.serial;
    check(host.request(0, transmitted(c)).empty(), "defence priority");
  };
  const auto initial = t.watchReport(w, 0);
  send(Appoint, t.adults.front().id);
  send(Goal, int(TownGoal::Defence));
  send(Style, int(LeadershipStyle::Reward));
  const auto desired = t.watchReport(w, 0);
  const int posts = desired.guards.target + desired.archers.target;
  check(posts == (int(t.adults.size()) + 2) / 3 && desired.guards.target > initial.guards.target &&
            desired.archers.target > initial.archers.target,
        "no additional trained posts");
  check(!desired.soldiers() && t.armoury[Resource::Sword] == 12 && t.armoury[Resource::WarSpear] == 2 &&
        t.armoury[Resource::Bow] == 6, "appointment changed the garrison or its weapons");
  bool training = false, forged = false;
  int payroll = 0;
  for (int tick = 0; tick < Community::day * 2; ++tick) {
    host.step();
    if (w.tick % tickRate)
      continue;
    const auto report = t.watchReport(w, 0);
    training |= report.guards.training + report.archers.training > 0;
    payroll = std::max(payroll, report.payroll);
    forged |= std::ranges::any_of(t.history, [](const Statement &h) { return h.reason == Entry::Forged; });
    check(t.leader.defenceOrder(), "early demobilisation after initial kit order");
  }
  auto after = t.watchReport(w, 0);
  check(training && forged && payroll > 0 &&
            after.soldiers() > initial.guards.target + initial.archers.target && after.guards.serving &&
            after.archers.serving && t.leader.bonuses,
        "watch did not recruit, equip or pay");
  send(Appoint, 0);
  check(!t.leader.defenceOrder() && t.watchReport(w, 0).soldiers() == after.soldiers(),
        "instant dismissal of soldiers");
}

void delegatedPolicy() {
  CouncilGame g;
  g.send(g.leader(Appoint, g.id));
  g.send(g.leader(Goal, int(TownGoal::Trade)));
  g.send(g.leader(Bonus, 5));
  g.send(g.leader(Tax, 30));
  g.send(g.leader(Style, int(LeadershipStyle::Entrust)));
  const auto &b = g.l.budget;
  check(g.l.entrusted() && g.l.rate() == 5 && b.reason == BudgetReason::Steady && !b.bonus,
        "prosperous leader did not start with persuasion and a lower levy");
  g.mirror();
  g.step(tickRate * 21);
  check(b.reason == BudgetReason::Behind && g.l.extraPay(g.side.stock[3]) == 5,
        "no incentive after progress stalled");
  g.send(g.leader(Bonus, 2));
  check(g.l.extraPay(b.reserve + 1) == 0 && g.l.extraPay(b.reserve + 2) == 2,
        "two simultaneous offers could spend into payroll");
  auto &town = const_cast<TownView &>(g.t);
  auto &worker = *town.find(g.id);
  g.side.stock[3] -= 4;
  town.pay(worker, 4);
  const int levy = g.family().civic.levy;
  check(levy == 20, "wages used the ceiling instead of the actual rate");
  g.side.stock[0] = 0;
  g.send(g.leader(Goal, int(TownGoal::Food)));
  check(g.l.budget.reason == BudgetReason::Food && b.bonus == 2, "food shortage got no priority");
  auto &home = town.families[worker.family];
  home.hunger = 1;
  g.send(g.leader(Tax, 20));
  check(!g.l.rate() && g.l.tax == 20 && g.family().civic.levy == levy,
        "hardship relief removed old debt or retained the old rate");
  g.mirror();
  home.hunger = 0;
  const int transfer = g.side.stock[3] - b.reserve + 1;
  home.coins += transfer;
  g.side.stock[3] -= transfer;
  check(!g.host.request(0, g.leader(Tax, 20)).empty() &&
            !g.host.request(0, g.leader(Style, int(LeadershipStyle::Entrust))).empty(),
        "unchanged settings triggered another review");
  g.send(g.leader(Appoint, g.t.adults.back().id));
  check(!g.l.rate(), "replacing the leader raised taxes");
  g.send(g.leader(Appoint, 0));
  g.mirror();
  g.send(g.leader(Appoint, g.id));
  check(!g.l.rate(), "reappointment raised taxes");
  g.send(g.leader(Tax, 15));
  check(!b.bonus && b.reason == BudgetReason::Payroll && g.l.rate() == 15,
        "a poor town overspent wages or the tax ceiling");
  g.send(g.leader(Tax, 0));
  check(!g.l.rate(), "zero tax cap ignored");
  g.send(g.leader(Style, int(LeadershipStyle::Persuade)));
  check(!g.l.entrusted() && b == TownBudget{}, "obsolete budget survived a manual override");
  g.mirror();
}

void publicIncome() {
  CouncilGame g;
  g.send(g.leader(Appoint, g.id));
  g.send(g.leader(Tax, 25));
  int opening = g.family().coins;
  auto &book = const_cast<TownView &>(g.t);
  auto &r = *book.find(g.id);
  for (int i = 0; i < 12; ++i) {
    --g.side.stock[3];
    book.pay(r, 1);
  }
  check(g.family().coins == opening + 12 && g.family().civic.levy == 300, "split wages changed the tax");
  g.mirror();
  g.send(g.leader(Tax, 0));
  --g.side.stock[3];
  book.pay(r, 1);
  check(g.family().civic.levy == 300, "rate changed past wages");
  auto &f = book.families[r.family];
  auto &poor = book.families.back();
  poor.civic.levy = 700;
  poor.policy.savings = 20;
  int coins = poor.coins;
  auto treasury = g.side.stock[3];
  g.w.tick = Community::day - 1;
  g.step();
  check(g.l.taxes == 3 && f.coins == opening + 10 && poor.coins == coins, "subsistence or daily tax");
  check(f.civic.taxes == 3 && poor.civic.waived == 7 && !poor.civic.taxes && !f.civic.levy &&
            !poor.civic.levy && g.side.stock[3] == treasury + 3 && g.logged(Entry::TreasuryTax),
        "tax failed to reach treasury");
  g.mirror();
}

void premium(bool cancelled) {
  CouncilGame g;
  g.side.stock[1] = 0;
  g.send(g.leader(Appoint, g.id));
  g.send(g.leader(Goal, int(TownGoal::Housing)));
  g.send(g.leader(Style, int(LeadershipStyle::Reward)));
  g.send(g.leader(Bonus, 3));
  g.send({Verb::Release, 0, 0, {}, {g.id}});
  g.until([&] { return g.r().agreement.premium != 0; }, 16);
  check(g.r().agreement.premium == 3 && g.t.heldCoins >= 3 && !g.l.bonuses, "reward not escrowed");
  g.mirror();
  auto household = g.family().coins;
  int previous = g.r().earned;
  auto collected = g.side.collected[1];
  g.send(g.leader(Bonus, 1));
  if (cancelled) {
    g.stop();
    check(!g.r().agreement.active() && !g.l.bonuses && g.logged(Entry::ReturnedPay),
          "reward kept on cancellation");
  } else {
    g.until([&] { return g.l.bonuses > 0; });
    check(g.l.bonuses == 3 && g.family().civic.rewards == 3 && g.side.collected[1] > collected &&
              g.l.progress && g.logged(Entry::CivicReward),
          "promise changed or paid without timber");
    check(g.r().earned >= previous + 3 && g.family().coins >= household + 3, "missing income");
  }
  check(coins(g.w, g.host) == g.purse, "bonus created coins");
  g.mirror();
}

void fortificationMandate(TownGoal goal) {
  CouncilGame g;
  g.send({Verb::Project, int(Palisade), 0, g.side.capital + Point{4, -9}});
  g.send(g.leader(Appoint, g.t.adults.back().id));
  g.send(g.leader(Goal, int(goal)));
  g.send(g.leader(Style, int(LeadershipStyle::Reward)));
  g.send(g.leader(Bonus, 3));
  g.send({Verb::Pledge, int(Job::Build), 5});
  g.send({Verb::Release, 0, 0, {}, {g.id}});
  g.until([&] { return g.w.count(0, Palisade); });
  const bool defence = goal == TownGoal::Defence;
  check(g.l.progress == int(defence) && g.l.bonuses == (defence ? 3 : 0),
        "fortification counted towards the wrong goal or earned the wrong reward");
  g.mirror();
}

void refusal(battle::rts::Penalty response, bool pardon) {
  CouncilGame g;
  g.side.stock[1] = 0;
  int leader = g.t.adults.back().id;
  g.send(g.leader(Appoint, leader));
  g.send(g.leader(Goal, int(TownGoal::Housing)));
  g.send(g.leader(Style, int(LeadershipStyle::Compel)));
  g.send(g.leader(LeadershipOrder::Penalty, int(response)));
  auto &f = const_cast<Family &>(g.family());
  f.civic.trust = 12;
  // Select a deterministic dissenting household, independent of test order.
  while (battle::hash(g.w.config.seed + f.id * 521u + g.id * 23u) % 100 < 80)
    ++g.w.config.seed;
  g.send({Verb::Release, 0, 0, {}, {g.id}});
  int before = f.coins;
  g.until([&] { return g.l.refusals > 0; }, 15);
  check(!g.r().agreement.active() && f.civic.nextCall > g.w.tick && f.civic.trust < 12,
        "refused contract was still forced");
  check(f.civic.refusals == 1 && g.logged(Entry::CivicRefusal), "no record of the household's refusal");
  if (response == battle::rts::Penalty::Fine) {
    check(g.l.fines == 2 && f.civic.fines == 2 && f.coins == before - 2 && g.logged(Entry::CivicFine),
          "fine accounting");
  } else {
    check(!g.l.fines && f.coins == before, "warning or extra duty seized money");
  }
  if (response == battle::rts::Penalty::Duty) {
    check(f.civic.duty && g.l.duties == 1, "missing household obligation");
    check(g.r().freeUntil > g.w.tick, "dissenter sent straight back to work");
    // The household needs a local forage during its protected time off.
    // A long scouting trip would consume the rest of the working day.
    f.pantry = 1;
    g.until([&] { return g.r().agreement.conscripted; }, 60);
    g.mirror();
    if (pardon) {
      check(!g.host.request(0, g.leader(Pardon, 65535)).empty() && g.l.duties == 1,
            "pardon accepted an unknown family");
      // Another household also owes a shift. Compact positions and
      // household identities are different even in the opening village.
      auto &other = const_cast<Family &>(g.t.families.back());
      check(other.id != f.id, "need two different households");
      ++other.civic.refusals;
      ++other.civic.duty;
      g.step(tickRate);
      auto order = g.leader(Pardon, f.id);
      g.send(order);
      check(other.civic.duty && g.l.duties == 1 && f.civic.pardoned == 1 && g.logged(Entry::CivicPardon),
            "selective pardon changed another family");
      check(!g.host.request(0, order).empty() && !g.host.request(0, g.leader(Pardon, f.id)).empty(),
            "retired duty forgiven twice");
      g.mirror();
      g.send(g.leader(Pardon, 0));
      check(other.civic.pardoned == 1 && !other.civic.duty, "town pardon missed a household");
      check(!g.r().agreement.conscripted && g.r().agreement.active(),
            "pardon left a forced shift or seized the wage");
    } else {
      g.until([&] { return !f.civic.duty; });
      check(g.l.progress && f.civic.served == 1 && !f.civic.pardoned, "no work for duty");
    }
    check(!f.civic.duty && !g.l.duties, "duty never cleared");
  }
  g.step(2 * tickRate);
  check(g.l.refusals == 1, "one refusal caused recurring fines");
  g.mirror();
}
} // namespace

int main() {
  mandate();
  publicIncome();
  delegatedPolicy();
  promises();
  defenceRecruitment();
  check(taxDay(true) == taxDay(false), "dismissal forgave unrest or reset the daily goal");
  premium(true);
  premium(false);
  fortificationMandate(TownGoal::Housing);
  fortificationMandate(TownGoal::Defence);
  using Policy = battle::rts::Penalty;
  refusal(Policy::Warning, false);
  refusal(Policy::Fine, false);
  refusal(Policy::Duty, true);
  refusal(Policy::Duty, false);
  std::puts("Leadership: appointments, policy validation, tax, subsistence, bonuses, warnings, fines, "
            "duties, pardons and private snapshots passed.");
}
