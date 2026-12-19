#include "council.hpp"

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
    return;
  }
  residentPicker(*candidate, 177);
  const bool chosen = candidate == trader;
  const bool eligible = !military(world().objects[candidate->id].kind) && !candidate->agreement.kit &&
                        (candidate->choice == Job::Auto || candidate->choice == Job::Trade);
  button(
      {42, 221, 170, 33},
      chosen   ? "Locate trader"
      : trader ? "Replace trader"
               : "Appoint trader",
      [this, chosen, id = candidate->id] {
        if (chosen) {
          pick(id);
          centre(world().objects[id].p);
          setPage(Page::Trader);
        } else
          command({Verb::TradeOffice, int(TradeOrder::Appoint), id});
      },
      chosen,
      chosen     ? "Centre the map on the trader"
      : eligible ? "The new trader finishes their current shift first."
                 : "Release them from their current role first.",
      eligible || chosen);
  button(
      {221, 221, 170, 33}, "Dismiss", [this] { command({Verb::TradeOffice, int(TradeOrder::Appoint), 0}); },
      false, "Revert to ordinary trade after any current delivery.", trader != nullptr);
  std::string status = "No appointment";
  if (trader) {
    const auto &u = world().objects[trader->id];
    const auto &a = trader->agreement;
    status = !m.open                          ? "Needs a market"
             : trader->job != Job::Trade      ? std::string(name(trader->job))
             : a.stage == Delivery::Returning ? "Returning"
             : a.stage == Delivery::Import    ? "Buying"
             : a.stage == Delivery::Export    ? "Selling"
                                              : "At market";
    if (u.load && trader->job == Job::Trade)
      status += format("   /   {} {}", u.load, name(u.cargo));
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
        {{"Collect 10% on private sales of 5+ coins.", "Minimum 1 coin. Food and crops are exempt."},
         {"Sell public surpluses to raise coin.", "Protect seed, food and building reserves."}},
        {{"Stock four kits beyond unfilled posts.", "Raise demand for stone and materials."},
         {"Buy kits, stone and ore first.", "Keep military supplies in town."}}};
    auto &hint = descriptions[int(choice)][!local];
    g.text(42, y + 69, hint[0], cream);
    g.text(42, y + 90, hint[1], muted, Font::Tiny);
  };
  strategy(320, TradeOrder::Domestic, office.domestic);
  strategy(439, TradeOrder::Foreign, office.foreign);
  divider(549);
  g.label(42, 570, "SETTLED TRADE");
  g.portrait(int(Resource::Gold), {375, 570}, 30);
  label(595, "Market tax", format("{} coins", office.collected), gold);
  label(620, "Exports", format("{} coins", office.receipts), green);
  label(645, "Imports", format("{} coins", office.spent), cream);
  divider(665);
  g.text(42, 688,
         !trader        ? "Appoint a resident to activate these policies."
         : !m.open      ? "Build a market to begin trading."
         : !m.automatic ? "Only your orders will be dispatched."
                        : "Manual orders take priority over new deals.",
         muted, Font::Tiny);
  button(
      {42, 710, 349, 33}, m.automatic ? "Automatic shipments   /   On" : "Automatic shipments   /   Off",
      [this] { command({Verb::TradePolicy, int(!town().market.automatic)}); }, m.automatic,
      "Agreed shipments keep their original terms.");
  button({42, 751, 170, 31}, "Supply & trade", [this] { setPage(Page::Market); });
  button(
      {221, 751, 170, 31}, "Take over trader", [this, id = office.resident] { viewControl.request(id); },
      false,
      !trader                   ? "Appoint a trader first."
      : viewControl.supported() ? "Walk their route and complete the shipment in person."
                                : "First person requires hardware ray tracing.",
      trader && viewControl.supported());
}
} // namespace battle::rts
