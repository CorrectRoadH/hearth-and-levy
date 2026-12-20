#pragma once
#include "item_art.hpp"
#include "town/handwork.hpp"
#include "ui/i18n.hpp"
#include <format>

namespace battle::rts {
// This is a view of the latest private ledger. Each key submits the same
// allocation or town order used in the RTS. It never mutates a local bag.
struct CounterPage {
  struct Action {
    char key = 0;
    std::string label;
    Command order;
    int next = -1;
  };
  std::string title, detail;
  int icon = portraits::provisions, index = 0, count = 1;
  std::array<Action, 3> actions{};
  void offer(char key, std::string label, Command order, int next = -1) {
    for (auto &action : actions)
      if (!action.key) {
        action = {key, std::move(label), std::move(order), next};
        break;
      }
  }
  void link(std::string label, int page) { offer('Q', std::move(label), {}, page); }
  int jump(int key) const {
    for (const auto &action : actions)
      if (action.key && action.key == key)
        return action.next;
    return -1;
  }
  const Command *order(int key) const {
    for (const auto &action : actions)
      if (action.key && action.key == key && action.next < 0)
        return &action.order;
    return nullptr;
  }
};

inline int counterAt(const World &w, const TownView &t, const Object &u, float yaw, float pitch) {
  if (!u.active() || u.stance != Stance::Ready || u.load || u.delay || t.control.resident != u.id)
    return 0;
  const auto *r = t.find(u.id);
  if (!r || r->agreement.active() || r->visit.active())
    return 0;
  const int id = interaction(w, u, yaw, pitch);
  return id && w.objects[id].owner == u.owner && building(w.objects[id].kind) ? id : 0;
}

inline CounterPage counterPage(const World &w, const TownView &t, const Object &u, int id, int index) {
  using std::format;
  using enum Resource;
  CounterPage page;
  if (t.hero.outlaw || !w.valid(id) || !t.find(u.id))
    return page;
  const bool civic=!t.hero.resident;
  const auto &b = w.objects[id];
  const auto &r = *t.find(u.id);
  const auto &f = t.families[r.family];
  const auto &side = w.sides[u.owner];
  const auto &market = t.market;
  const auto kind = b.kind;
  const auto site = name(kind, w.faction(u.owner));
  auto choose = [&](int count) {
    page.count = count;
    page.index = ((index % count) + count) % count;
    return page.index;
  };
  auto transfer = [&](char key, std::string label, Allocation mode, Resource g) {
    page.offer(key, std::move(label),
               {Verb::Allocate, int(g), int(mode), {}, {u.id, f.house, id}, false, 1});
  };
  auto counter = [&](CounterAction action, int target = 0, int quantity = 0, int price = 0,
                     people::Style style = {}) {
    return counterOrder(t, r, id, action, target, quantity, price, style);
  };
  auto showRoom = [&]() {
    const bool home = residence(kind);
    const int capacity = home ? householdSize(kind) : garrisonLimit(kind);
    const int used = int(std::ranges::count_if(
        w.actors, [&](int actor) { return w.objects[actor].alive() && w.objects[actor].inside == id; }));
    page.title = home ? i18n::trf("Home    /    {} meals    {} firewood", f.pantry, f.firewood)
                      : i18n::trf("{}    /    Shelter", i18n::tr(site));
    page.detail = i18n::trf("{} inside    /    {} places", used, capacity);
    if (used < capacity)
      page.offer('E', home ? "Rest inside" : "Take shelter", counter(CounterAction::Rest));
    if (military(u.kind) && kind == Kind::Town)
      page.offer('F', "Stand down", counter(CounterAction::StandDown));
  };
  auto guard = [&]() {
    if (!civic || !b.complete() || !sentrySite(kind))
      return;
    bool guarded = t.watch.focus == id;
    page.offer('Q', guarded ? "End patrol" : "Patrol here",
               {Verb::WatchPlan, int(WatchRule::Protect), guarded ? 0 : id});
  };
  const bool damagedShelter =
      b.complete() && b.hp < b.maxHp && (garrisonLimit(kind) || (residence(kind) && id == f.house));
  if (damagedShelter && choose(2) == 1) {
    showRoom();
    guard();
    return page;
  }
  if (!b.complete() || b.hp < b.maxHp) {
    page.icon = int(kind == Kind::Wall ? Stone : Wood);
    page.title =
        format("{}    /    {}%", i18n::tr(site), b.complete() ? 100 * b.hp / b.maxHp : int(100 * b.progress()));
  } else if (residence(kind)) {
    const auto *box = t.chest(id);
    if (!box || id != f.house || box->family != f.id) {
      page.title = site;
      page.detail = box && box->family ? "Another household lives here" : "Waiting for a household";
      guard();
      return page;
    }
    // Present only items that actually exist. The item ID, garment serial
    // and address at the moment of the key press travel together.
    const auto fit = people::bodyFor(w.personSeed(u.id));
    std::array<Resource, std::size(goods) + people::garmentCount> items{};
    int count = 0;
    for (auto g : goods)
      if (box->stock[g] || r.possessions[g])
        items[count++] = g;
    const int roomIndex = count;
    for (int i = 0; i < people::garmentCount; ++i) {
      const auto &spare = f.spares[i + people::garmentCount * int(fit)];
      if (spare.serial && spare.condition && spare.style.fits(fit))
        items[count++] = garment(people::Slot(i));
    }
    // Leave the opening item at the top of the list while keeping a
    // room page available when all three keys are needed for a transfer.
    const int pos = choose(count + 1);
    if (pos == roomIndex) {
      showRoom();
      guard();
      return page;
    }
    auto g = items[pos - (pos > roomIndex)];
    if (g >= Hat) {
      auto slot = people::Slot(int(g) - int(Hat));
      const auto &spare = f.spares[int(slot) + people::garmentCount * int(fit)];
      page.icon = portraits::garment(slot, spare.style);
      page.title = i18n::trf("Wardrobe    /    {}", i18n::tr(people::cutName(slot, spare.style)));
      page.detail = i18n::trf("{}% condition    /    At home", spare.condition);
      Command change{Verb::SwapGarment, int(slot), 0, {}, {u.id, f.house, id}};
      change.serial = spare.serial;
      page.offer('E', "Wear", std::move(change));
    } else {
      page.icon = int(g);
      page.title = i18n::trf("Home    /    {}", i18n::tr(name(g)));
      int room = chestLimit(kind) - box->used() - t.reservedSpace(id);
      page.detail =
          i18n::trf("Bag {}    /    Chest {}    /    {} free", r.possessions[g], box->stock[g], room);
      if (r.possessions[g] && room > 0)
        transfer('E', "Store", Allocation::Deposit, g);
      if (box->stock[g]) {
        transfer('F', "Take", Allocation::Withdraw, g);
        if (g == Food || g == Wood)
          transfer('Q', g == Food ? "Stock pantry" : "Fuel hearth", Allocation::StockPantry, g);
      }
    }
    if (!page.order('Q'))
      page.link("Rest", roomIndex);
    return page;
  } else if (store(kind) || kind == Kind::Market) {
    constexpr int n = int(std::size(goods));
    int pos = choose(kind == Kind::Market && civic ? 2 * n : n + (kind == Kind::Town));
    if (kind == Kind::Town && pos == n) {
      showRoom();
      guard();
      return page;
    }
    const auto g = goods[pos % n];
    int stock = t.balance(side, g), bag = r.possessions[g];
    page.icon = int(g);
    if (kind == Kind::Market) {
      if (pos >= n) {
        const auto &line = t.counter.lines[int(g)];
        page.title = i18n::trf("Town freight    /    {}", i18n::tr(name(g)));
        if (market.office.resident && market.office.resident != u.id)
          page.detail = "The appointed trader has this route";
        else if (market.request.quantity)
          page.detail = t.counter.quantity ? "Collect the pending shipment first"
                                           : "Pending shipment awaits supplies";
        else if (u.kind != Kind::Worker)
          page.detail = "Stand down from the watch first";
        else if (!t.shiftPay(r, Job::Trade, side.stock[3], side.stock[0]).funded())
          page.detail = "Town cannot cover the carrier's wage";
        else if (t.counter.site != id || !line.buyPrice)
          page.detail = "No post available";
        else {
          page.detail =
              i18n::trf("Stock {}    /    Treasury {}    /    Goal {}", stock, side.stock[3], market.goal[g]);
          if (line.buy)
            page.offer('E', i18n::trf("Import {} for {}", line.buy, line.buy * line.buyPrice),
                       counter(CounterAction::Import, int(g), line.buy, line.buyPrice));
          if (line.sell)
            page.offer('F', i18n::trf("Export {} for {}", line.sell, line.sell * line.sellPrice),
                       counter(CounterAction::Export, int(g), line.sell, line.sellPrice));
          if (!line.buy && !line.sell)
            page.detail = "Neither side can fund a load";
        }
        page.link("My purse", pos - n);
        return page;
      }
      const int price = market.price[g];
      const int levy = market.office.tax(g, price);
      page.title = i18n::trf("Market    /    {}    /    {} coins", i18n::tr(name(g)), price);
      page.detail = i18n::trf("Bag {}    /    Purse {}    /    Stock {}    /    Wanted {}", bag, f.coins,
                           stock, market.wanted[g]);
      if (price > 0 && stock && f.coins - price >= (g == Food ? 0 : 4))
        transfer('E', "Buy one", Allocation::Buy, g);
      if (price > 0 && bag && market.wanted[g] && side.stock[3] - price >= market.goal[Gold])
        transfer('F', i18n::trf("Sell for {}", price - levy), Allocation::Sell, g);
      if(civic)page.link("Town freight", pos + n);
      return page;
    } else {
      page.title = i18n::trf("Town stores    /    {}", i18n::tr(name(g)));
      page.detail = i18n::trf("Stock {}    /    Goal {}    /    Bag {}", stock, market.goal[g], bag);
      if (civic && stock > 0)
        transfer('E', "Issue one", Allocation::Grant, g);
      const int goal = std::min(g == Sword ? 32 : 500, market.goal[g] + (g == Sword ? 1 : 5));
      if (bag)
        page.offer('F', "Donate one", counter(CounterAction::Donate, int(g), 1));
      else if (civic && goal > market.goal[g])
        page.offer('F', i18n::trf("Aim for {}", goal), {Verb::Reserve, int(g), goal});
    }
    if (kind == Kind::Town)
      page.link("Shelter", n);
    else
      guard();
    return page;
  } else if (kind == Kind::Farm) {
    const auto g = crops[choose(int(std::size(crops)))];
    const auto plan = b.field.plan;
    page.icon = int(g);
    page.title = i18n::trf("Next sowing    /    {}", i18n::tr(name(g)));
    page.detail = i18n::trf("{} seeds    /    {} s to grow    /    Plan {}", t.granary[g], cropInfo(g).seconds,
                         i18n::tr(plan == Count ? "Auto" : name(plan)));
    if (civic && plan != g)
      page.offer('E', "Plant next", {Verb::CropPlan, int(g), id});
    if (civic && plan != Count)
      page.offer('F', "Rotate", {Verb::CropPlan, int(Count), id});
    guard();
    return page;
  } else if (fortification(kind) || kind == Kind::Tower) {
    if(!civic){
      if(garrisonLimit(kind))showRoom();
      else {page.title=site;page.detail="Defended by the town watch";}
      return page;
    }
    if (choose(kind == Kind::Tower ? 3 : 2) == 2) {
      showRoom();
      guard();
      return page;
    }
    bool bows = page.index != 0;
    auto rule = bows ? WatchRule::Archers : WatchRule::Guards;
    int minimum = bows ? t.watch.archers : t.watch.guards;
    page.icon = int(Sword);
    page.title = i18n::trf("{}    /    {} strength", i18n::tr(site), b.hp);
    page.detail = i18n::trf("Town watch    /    {} {} requested", minimum, i18n::tr(bows ? "archers" : "guards"));
    if (t.watch.archers + t.watch.guards < w.config.limit)
      page.offer('E', "Recruit one", {Verb::WatchPlan, int(rule), minimum + 1});
    if (minimum)
      page.offer('F', "One fewer", {Verb::WatchPlan, int(rule), minimum - 1});
    if (kind == Kind::Tower)
      page.link("Shelter", 2);
    else
      guard();
    return page;
  } else {
    page.title = site;
    page.icon = int(kind == Kind::Pasture   ? Wool
                    : kind == Kind::Weaver  ? Cloth
                    : kind == Kind::Tannery ? Leather
                    : kind == Kind::Tailor  ? Dye
                                            : Sword);
  }
  const bool tailor = kind == Kind::Tailor && b.complete() && b.hp == b.maxHp;
  constexpr int tiers = int(people::Quality::Count);
  if (tailor && choose(1 + people::garmentCount * tiers)) {
    const auto slot = people::Slot((page.index - 1) / tiers);
    const int level = (page.index - 1) % tiers;
    const auto fit = people::bodyFor(w.personSeed(u.id));
    const bool boots = slot == people::Slot::Boots;
    // A distinct cut, pattern and dye per tier. Each option is a real
    // garment with a recipe; the portrait and order share the same style.
    const people::Style style{people::Quality(level),
                              level == 0 || boots ? people::Pattern::Solid
                              : level == 1        ? people::Pattern::Stripes
                                                  : people::Pattern::Embroidery,
                              boots        ? people::Dye::Umber
                              : level == 0 ? people::Dye::Flax
                              : level == 1 ? people::Dye::Sage
                                           : people::Dye::Madder,
                              uint8_t(level), fit};
    const Request order{slot, style};
    const int price = priceOf(t, order);
    const auto cost = recipe(order);
    const auto &bin = f.spares[int(slot) + people::garmentCount * int(fit)];
    page.icon = portraits::garment(slot, style);
    page.title =
        i18n::trf("{} {}    /    {} coins", i18n::tr(people::name(style.tier)), i18n::tr(people::cutName(slot, style)), price);
    if (r.fitting)
      page.detail = "The tailor is filling your order";
    else if (!f.house)
      page.detail = "A home wardrobe is needed";
    else if (bin.serial)
      page.detail = "Your wardrobe already holds a spare";
    else if (!market.open)
      page.detail = "Open a market for clothing orders";
    else if (r.preferenceOrder == order && r.commissionLimit >= price) {
      const bool stocked =
          std::ranges::all_of(goods, [&](auto x) { return t.balance(side, x) >= cost[x]; });
      page.detail = f.hunger > 1 || std::min(r.budget, f.coins) < price ? "Ordered    /    Saving up"
                    : stocked ? "Ordered    /    Delivery to your home"
                              : "Ordered    /    Waiting for supplies";
    } else {
      std::string need;
      for (auto x : {Cloth, Leather, Dye})
        if (cost[x])
          need += format("{} {}   ", cost[x], i18n::tr(name(x)));
      page.detail = i18n::trf("{} /   Budget {}", need, std::min(r.budget, f.coins));
      page.offer('E', r.preferenceOrder.active() ? "Replace order" : "Order",
                 counter(CounterAction::Commission, int(slot), 0, price, style));
    }
    if (r.preferenceOrder.active() && !r.fitting)
      page.offer('F', "Cancel order", counter(CounterAction::ClearCommission));
    page.link("Work", 0);
    return page;
  }
  auto job = jobAt(b, kind == Kind::Pasture);
  if (job != Job::Auto) {
    int bonus = t.bonus[int(job)];
    page.detail = i18n::trf("{}    /    Town bonus {} per shift", i18n::tr(name(job)), bonus);
    if (civic && bonus < 5)
      page.offer('E', "Raise bonus", {Verb::Pledge, int(job), bonus + 1});
    if (civic && bonus > 0)
      page.offer('F', "Lower bonus", {Verb::Pledge, int(job), bonus - 1});
  }
  if (damagedShelter)
    page.link("Shelter", 1);
  else if (tailor)
    page.link("Order clothes", 1);
  else if (military(u.kind) && b.complete() && (kind == Kind::Barracks || kind == Kind::Range))
    page.offer('Q', "Stand down", counter(CounterAction::StandDown));
  else
    guard();
  return page;
}
} // namespace battle::rts
