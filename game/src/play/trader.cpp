#include "council.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;

void Council::trader() {
  const auto &m = town().market;
  const auto &office = m.office;
  const auto *trader = town().find(office.resident);
  const auto *candidate = person();
  heading("Trade office", Mark::Coin, 701);
  if (!candidate) {
    g.text(42, 200, "No residents available.", muted);
    button({42, 221, 349, 33}, "Supply & trade", [this] { setPage(Page::Market); });
    return;
  }
  residentPicker(*candidate, 177);
  const bool chosen = candidate == trader;
  auto eligible = [this](const Resident &r) {
    return world().valid(r.id) && !military(world().objects[r.id].kind) && !r.agreement.training() &&
           (r.choice == Job::Auto || r.choice == Job::Trade);
  };
  Box action{42, 221, 170, 33};
  if (chosen) {
    button(action, "Locate trader", [this, id = candidate->id] {
      if (world().valid(id)) {
        follow = false;
        centre(world().objects[id].p);
      }
    }, false, "Centre the map on the trader");
  } else if (eligible(*candidate)) {
    button(action, trader ? "Replace trader" : "Appoint trader",
           [this, id = candidate->id] { command({Verb::TradeOffice, int(TradeOrder::Appoint), id}); },
           !trader, "The new trader finishes their current shift first.");
  } else {
    // Inspect a free resident first. Only the appointment sends an order.
    const auto &adults = town().adults;
    auto available = std::ranges::find_if(adults, [&](const Resident &r) { return &r != trader && eligible(r); });
    if (available != adults.end())
      button(action, "Find candidate", [this, id = available->id] { pick(id); setPage(Page::Trader); },
             false, "This resident has other duties. Show a resident who can trade.");
    else
      button(action, "Work orders", [this, id = candidate->id] { pick(id); workOrders = true; },
             false, "Release a resident from another assignment first.");
  }
  if (trader)
    button({221, 221, 170, 33}, "Dismiss", [this] { command({Verb::TradeOffice, int(TradeOrder::Appoint), 0}); },
           false, "Revert to ordinary trade after any current delivery.");
  else
    g.text(391, 237, eligible(*candidate) ? "Available for trade" : "Assigned elsewhere",
           eligible(*candidate) ? green : muted, Font::Tiny, Aln::Right);
  std::string status = std::string(i18n::tr("No appointment"));
  if (trader) {
    const auto &u = world().objects[trader->id];
    const auto &a = trader->agreement;
    status = std::string(i18n::tr(!m.open                          ? "Needs a market"
             : trader->job != Job::Trade      ? name(trader->job)
             : a.stage == Delivery::Returning ? "Returning"
             : a.stage == Delivery::Import    ? "Buying"
             : a.stage == Delivery::Export    ? "Selling"
                                              : "At market"));
    if (u.load && trader->job == Job::Trade)
      status += format("   /   {} {}", u.load, i18n::tr(name(u.cargo)));
  }
  label(277, trader ? residentName(trader->id) : "Trader", status, trader ? gold : muted);
  divider(298);
  auto strategy = [&](float y, TradeOrder order, TradePolicy choice) {
    bool local = order == TradeOrder::Domestic;
    g.label(42, y, local ? "AT HOME" : "FOREIGN TRADE");
    for (int i = 0; i < 3; ++i) {
      button(
          {42 + 118.f * i, y + 16, 113, 34}, std::array{"Economy", "Tax", "Defence"}[i],
          [this, i, order] { command({Verb::TradeOffice, int(order), i}); }, int(choice) == i);
    }
    static constexpr const char *descriptions[][2][2] = {
        {{"Meet town and household needs.", "Leave private sales untaxed."},
         {"Buy shortages and sell extra stock.", "Prefer lower prices at known markets."}},
        {{"Collect 10% on private sales of 5+ coins.", "Minimum 1 coin. Meals, crops and fish exempt."},
         {"Sell public surpluses to raise coin.", "Protect seed, food and building reserves."}},
        {{"Keep spare weapons and protection.", "Raise demand for stone and materials."},
         {"Buy weapons, stone and ore first.", "Keep military supplies in town."}}};
    auto &hint = descriptions[int(choice)][!local];
    g.text(42, y + 69, hint[0], cream);
    g.text(42, y + 90, hint[1], muted, Font::Tiny);
  };
  strategy(320, TradeOrder::Domestic, office.domestic);
  strategy(439, TradeOrder::Foreign, office.foreign);
  divider(549);
  if (m.open || office.collected || office.receipts || office.spent) {
    g.label(42, 570, "SETTLED TRADE");
    g.portrait(int(Resource::Gold), {375, 570}, 30);
    label(595, "Market tax", i18n::trf("{} coins", office.collected), gold);
    label(620, "Exports", i18n::trf("{} coins", office.receipts), green);
    label(645, "Imports", i18n::trf("{} coins", office.spent), cream);
  } else {
    const bool underway = world().count(session.local, Kind::Market, false) > 0;
    const bool planned = std::ranges::find(town().plans, Kind::Market, &Proposal::kind) != town().plans.end();
    const auto cost = spec(Kind::Market).cost;
    const bool funded = side().canPay(cost);
    const bool full = !funded && town().plans.size() >= TownView::planLimit;
    g.label(42, 570, underway ? "MARKET CONSTRUCTION" : planned ? "MARKET PLANNED" : "OPEN A MARKET");
    if (underway || planned || full) {
      g.text(42, 597, underway ? "Shipments begin when the stalls open." :
             planned ? "The town has a market in its plans." : "The project queue is full.", cream);
      button({42, 616, 349, 34}, full && !planned && !underway ? "Review projects" : "View market project",
             [this, underway, planned] { setPage(underway || planned ? Page::Market : Page::Projects); });
    } else {
      g.text(42, 597, i18n::trf("{} wood and {} stone", cost[1], cost[2]), cream);
      button({42, 616, 349, 34}, funded ? "Place market" : "Plan market",
             [this, funded] { startPlan(Kind::Market, !funded); }, trader != nullptr,
             funded ? "Choose a site for the stalls." : "Choose a site and gather the missing materials.");
    }
  }
  divider(665);
  g.text(42, 688,
         !trader        ? "Appoint a resident to activate these policies."
         : !m.open      ? "The trader will follow these priorities on opening."
         : !m.automatic ? "Only your orders will be dispatched."
                        : "Manual orders take priority over new deals.",
         muted, Font::Tiny);
  button(
      {42, 710, 349, 33}, m.automatic ? "Automatic shipments   /   On" : "Automatic shipments   /   Off",
      [this] { command({Verb::TradePolicy, int(!town().market.automatic)}); }, m.automatic,
      "Agreed shipments keep their original terms.");
  const bool takeOver = trader && viewControl.supported();
  button({42, 751, takeOver ? 170.f : 349.f, 31}, "Supply & trade", [this] { setPage(Page::Market); },
         false, "Set reserve targets, compare offers and order shipments.");
  if (takeOver)
    button({221, 751, 170, 31}, "Take over trader", [this, id = office.resident] { viewControl.request(id); },
           false, "Walk their route and complete the shipment in person.");
}
} // namespace battle::rts
