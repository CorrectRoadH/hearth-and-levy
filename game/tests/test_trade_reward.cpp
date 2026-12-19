#include "council_fixture.hpp"

using namespace council_test;

namespace {
enum class Budget { ExactCost, OneShort, Funded, Automatic };

void importOrder(LeadershipStyle style, Budget budget) {
  CouncilGame g;
  const int stall = g.spawn(Market, {0, -9});
  g.spawn(Farm, {-2, 11});
  g.step(tickRate);
  for (const auto &f : g.t.families) {
    Command close{Verb::Household, int(HouseRule::Trade), int(Shopping::Closed), {}, {f.house}};
    close.serial = f.id;
    g.send(close);
  }
  g.send({Verb::Charter, int(Charter::Wages)});
  g.send(g.leader(LeadershipOrder::Appoint, g.id));
  g.send(g.leader(LeadershipOrder::Goal, int(TownGoal::Trade)));
  g.send(g.leader(LeadershipOrder::Style, int(style)));

  // Let the entrusted leader offer a catch-up bonus on a real stalled goal.
  // Keep enough for the ordinary wage and the full order in every case.
  constexpr int wage = 3, quantity = 11;
  const int cost = quantity * g.host.exchange().quote(Resource::Wood, true);
  int cash = wage + cost;
  if (budget == Budget::Automatic) {
    // The regular market keeps 18 beyond the town's reserve. The remaining
    // money buys eleven timber. A bonus here would quietly cut the load.
    cash += g.t.market.goal[Resource::Gold] + 18;
    g.send({Verb::Reserve, int(Resource::Wood), 160});
    g.send({Verb::TradePolicy, 1});
  } else {
    if (budget != Budget::ExactCost)
      cash += g.l.reward + g.l.budget.reserve - (budget == Budget::OneShort);
    g.send({Verb::Buy, int(Resource::Wood), quantity, {}, {stall}});
  }
  const int reward = budget == Budget::Funded ? g.l.reward : 0;
  g.w.sides[1].stock[3] += g.side.stock[3] - cash;
  g.side.stock[3] = cash;
  g.step(Community::day / 6 + tickRate);
  check(g.l.extraPay(cash - wage) == g.l.reward && g.side.stock[3] == cash,
        "expected a leader bonus before allowing for the purchase");

  // Release to the ordinary scheduler. A direct job assignment would bypass
  // the call for volunteers and never exercise the leader's offer.
  g.send({Verb::Release, 0, 0, {}, {g.id}});
  g.send({Verb::TradeOffice, int(TradeOrder::Appoint), g.id});
  Command hold{Verb::Hold};
  for (const auto &r : g.t.adults)
    if (r.id != g.id)
      hold.ids.push_back(r.id);
  g.send(hold);
  g.until([&] { return g.r().job == Job::Trade && g.r().agreement.active(); }, 5);
  const auto &a = g.r().agreement;
  const int ticket = a.ticket;
  check(a.coins == wage && a.premium == reward && g.t.heldCoins == wage + reward,
        "hiring did not protect the purchase price and the entrusted payroll floor");
  g.mirror();
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  check(a.ticket == ticket && a.quota == quantity && a.good == Resource::Wood && g.u.load == cost &&
            g.u.cargo == Resource::Gold && !g.t.market.request.quantity,
        "trade bonus shrank the order or forced a second hire");
  check(g.side.stock[3] == cash - wage - reward - cost && !g.l.bonuses && !g.r().earned,
        "wrong balance or early payment on dispatch");
  g.send({Verb::TradePolicy, 0});
  g.until([&] { return g.side.trips == 1; }, 42);
  check(g.t.market.office.spent == cost && g.l.completed == 1 && g.l.bonuses == reward &&
            g.family().civic.rewards == reward && g.r().earned == wage + reward,
        "cart did not settle one trip and pay the promised amount on return");
  g.mirror();
}
} // namespace

int main() {
  for (auto style : {LeadershipStyle::Reward, LeadershipStyle::Entrust})
    for (auto budget : {Budget::ExactCost, Budget::OneShort, Budget::Funded, Budget::Automatic})
      importOrder(style, budget);
  std::puts("Trade premiums preserve orders, wages and entrusted reserves.");
}
