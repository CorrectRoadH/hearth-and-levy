#include "council.hpp"
#include "item_art.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
using Garment = people::Slot;

void Council::changePerson(int delta) {
  auto &adults = town().adults;
  if (adults.empty())
    return;
  auto keep = page;
  int n = int(adults.size()), i = int(person() - adults.data());
  pick(adults[(i + n + delta) % n].id);
  bag.building = 0;
  bag.menu = {};
  bag.offset = 0;
  if (follow)
    centre(world().objects[selected.front()].p);
  setPage(keep);
}
void Council::residentPicker(const Resident &r, float y) {
  auto &family = town().families[r.family];
  std::string house =
      world().valid(family.house) ? objectName(world().objects[family.house].kind) : std::string(i18n::tr("Household"));
  button({42, y, 32, 35}, "<", [this] { changePerson(-1); }, false, "Previous resident");
  button({359, y, 32, 35}, ">", [this] { changePerson(1); }, false, "Next resident");
  auto label = format("{}   /   {} {}", residentName(r.id), house, family.id);
  g.text(216, y + 17, label, cream, g.length(label, Font::Button) > 269 ? Font::Bold : Font::Button,
         Aln::Middle);
  hit(
      {77, y, 279, 35},
      [this, id = r.id] {
        if (world().valid(id))
          centre(world().objects[id].p);
      },
      "Locate resident");
}
void Council::stores(Store which, int building) {
  bag.store = which;
  bag.offset = 0;
  bag.menu = {};
  bag.building = building;
  setPage(Page::Inventory);
}

void Council::inventory() {
  const TownView &t = town();
  const auto &w = world();
  const bool home = bag.store == Store::Home, own = bag.store == Store::Personal;
  heading("Inventory", Mark::House, 703);
  for (int i = 0; i < 3; i++) {
    auto next = Store(i);
    button(
        {42 + i * 118.f, 178, 113, 36}, std::array{"Town", "Personal", "Home"}[i],
        [this, next] { stores(next); }, bag.store == next);
  }
  const Resident *r = person();
  if (home && bag.building) {
    auto owner = std::ranges::find_if(
        t.adults, [&](const Resident &v) { return t.families[v.family].house == bag.building; });
    if (owner == t.adults.end()) {
      bag.menu = {};
      if (w.valid(bag.building)) {
        auto &b = w.objects[bag.building];
        g.text(42, 269, objectName(b.kind), gold, Font::Heading);
        g.text(42, 311, b.complete() ? "Awaiting a household" : "Under construction", cream, Font::Bold);
        label(356, "Residents", i18n::trf("Up to {}", householdSize(b.kind)));
        label(384, "Storage", i18n::trf("{} goods", chestLimit(b.kind)));
      } else
        g.text(42, 274, "This home is no longer standing.", muted);
      button({42, 422, 349, 37}, "View households", [this] { openFamily(0); });
      return;
    }
    if (!r || t.families[r->family].house != bag.building) {
      r = &*owner;
      index = int(r - t.adults.data());
      activeGroup = -1;
      selected = {r->id};
      bag.menu = {};
    }
  }
  if (!r) {
    bag.menu = {};
    g.text(42, 276, "No resident is available.", muted);
    return;
  }
  auto &family = t.families[r->family];
  auto *chest = t.chest(family.house);
  residentPicker(*r, 224);
  if (home && (!chest || !w.valid(family.house))) {
    bag.menu = {};
    g.text(42, 301, "This household needs a home.", gold, Font::Bold);
    g.text(42, 336, "Plan a house to unlock a private chest.", muted);
    button(
        {42, 376, 349, 39}, "Housing projects",
        [this] {
          projectGroup = 0;
          setPage(Page::Projects);
        },
        true);
    return;
  }
  if (home) {
    auto &b = w.objects[family.house];
    int reserved = t.reservedSpace(family.house);
    g.text(42, 282, i18n::trf("{} of {} stored", chest->used(), chestLimit(b.kind)), gold, Font::Bold);
    if (reserved)
      g.text(193, 282, i18n::trf("{} held", reserved), muted, Font::Tiny);
    button(
        {290, 266, 101, 31}, "Locate",
        [this, id = b.id] {
          if (world().valid(id)) {
            site = id;
            follow = false;
            centre(world().objects[id].p);
          }
        },
        false, "Centre on the family home");
    g.text(42,313,i18n::trf("{} meals    {} fuel    {} coins",family.pantry,family.firewood,family.coins),cream,Font::Tiny);
    button({290,301,101,27},"Household",[this,id=family.id]{openFamily(id);},false,"Manage food, fuel and spending");
  } else {
    g.portrait(int(Resource::Gold), {59, 286}, 35);
    int money = own ? r->pocket : side().stock[3];
    g.text(86, 277, own ? "Personal purse" : "Town treasury", muted, Font::Tiny);
    g.text(86, 298, i18n::trf("{} coins", money), gold, Font::Bold);
    button({237, 269, 154, 36}, own ? "Life Skills" : "Supply & trade",
           [this, own] { setPage(own ? Page::Skills : Page::Market); });
  }
  divider(333);
  struct Row {
    Resource good;
    int n;
    const Item *item;
    bool equipped=false;
  };
  std::vector<Row> rows;
  auto addGoods = [&]() {
    for (auto key : goods) {
      int n = home ? chest->stock[key] : own ? r->possessions[key] : t.balance(side(), key);
      if (n || bag.showEmpty)
        rows.push_back({key, n, nullptr});
    }
  };
  auto addGarment = [&](int slot, const Item &item) {
    if (item.serial)
      rows.push_back({garment(Garment(slot)), 1, &item});
  };
  if (own || home) {
    if (home)
      for (int i = 0; i < int(family.spares.size()); ++i)
        addGarment(i % people::garmentCount, family.spares[i]);
    else
      for (int i = 0; i < people::garmentCount; ++i)
        addGarment(i, r->clothes[i]);
  }
  if(own){
    for(auto key:goods)if(r->equipped.pieces.has(key)){
      const int count=key==Resource::Pebble?w.objects[r->id].stones:1;
      rows.push_back({key,count,nullptr,true});
    }
  }
  addGoods();
  bag.rows = int(rows.size());
  bag.offset = std::clamp(bag.offset, 0, std::max(0, bag.rows - 5));
  g.label(42, 355, home ? "FAMILY CHEST" : own ? "WORN & OWNED" : "PUBLIC GOODS");
  button(
      {255, 340, 136, 30}, bag.showEmpty ? "Hide empty" : "Show empty",
      [this] {
        bag.showEmpty = !bag.showEmpty;
        bag.offset = 0;
        bag.menu = {};
      },
      bag.showEmpty);
  if (rows.empty()) {
    g.portrait(portraits::provisions, {216, 455}, 76, .72f);
    g.text(216, 523, home ? "The chest is empty." : "No goods in storage.", cream, Font::Bold, Aln::Middle);
    if (home)
      button({69, 555, 295, 38}, "Send goods from town", [this] { stores(Store::Town); }, true);
  }
  for (int j = 0; j < 5 && bag.offset + j < bag.rows; ++j) {
    const auto [item, count, piece, equipped] = rows[bag.offset + j];
    int serial = piece ? piece->serial : 0;
    bool active = !equipped && bag.menu.good == item && bag.menu.serial == serial;
    Box row{40, 376.f + 57 * j, 352, 53};
    bool over = row.has(mouse);
    g.rect(row, active ? light : over ? blue : 0x203238, active || over ? .96f : .64f);
    g.fade(row, active ? gold : brass, over ? .16f : .077f, false, true);
    if (over || active)
      g.border(row, brass, .68f);
    int icon = int(item);
    std::string title(name(item)), sub;
    if (piece) {
      auto slot = Garment(int(item) - int(Resource::Hat));
      auto &style = piece->style;
      icon = portraits::garment(slot, style);
      title = std::string(i18n::tr(people::cutName(slot, style)));
      sub = format("{}  /  {}  /  {}", i18n::tr(home ? people::name(style.fit) : "Worn"), i18n::tr(people::name(style.tier)),
                   i18n::tr(people::name(style.dye)));
    } else
      sub = std::string(i18n::tr(equipped?(r->equipped.loan(item)?"Equipped   /   Town loan":"Equipped   /   Personal"):portraits::purpose(item)));
    auto y = row.centre().z;
    g.portrait(icon, {70, y}, 49, count ? 1.f : .45f);
    g.text(102, y - 10, title, count ? cream : muted, Font::Bold);
    g.text(102, y + 11, sub, muted, Font::Tiny);
    g.text(378, y, piece ? format("{}%", piece->condition) : format("{}", count),
           piece && piece->condition < 25 ? red
           : count                        ? gold
                                          : dim,
           Font::Button, Aln::Right);
    if(equipped){
      if(improvised(item)){
        auto gear=[this,id=r->id]{selected={id};setPage(Page::Orders);};
        hit(row,gear,"Field orders and stand down",gear);
        continue;
      }
      hit(row,[this,item]{article=item;setPage(Page::Armoury);},"Inspect or return at the armoury",
          [this,item]{article=item;setPage(Page::Armoury);});
      continue;
    }
    auto openMenu = [this, item, serial, id = r->id, house = family.house, y] {
      bag.menu = {item, id, house, 1, serial, y};
    };
    hit(row, openMenu, piece ? "Inspect garment or arrange a fitting" : "Choose an amount and destination",
        openMenu);
  }
  if (home && !bag.rows) {
    button(
        {42, 663, 349, 35}, "Request clothing", [this] { setPage(Page::Clothing); }, false,
        "Manage household clothing");
  }
  if (bag.rows > 5) {
    button(
        {42, 667, 66, 30}, "Prev", [this] { bag.offset = std::max(0, bag.offset - 5); }, false, "Scroll up",
        bag.offset > 0);
    button(
        {325, 667, 66, 30}, "Next", [this] { bag.offset = std::min(bag.rows - 5, bag.offset + 5); }, false,
        "Scroll down", bag.offset + 5 < bag.rows);
    g.text(216, 682, i18n::trf("{} - {} of {}", bag.offset + 1, bag.offset + 5, bag.rows), muted, Font::Tiny,
           Aln::Middle);
  }
  divider(708);
  auto &v = r->visit;
  if (v.active()) {
    bool inside = w.objects[r->id].inside == v.destination;
    g.text(42, 731, name(v.action), gold, Font::Bold);
    g.text(390, 731,
           inside                  ? "Inside"
           : r->agreement.active() ? "After work"
                                   : "On the way",
           green, Font::Tiny, Aln::Right);
    g.text(42, 760,
           v.changing() ? std::string(i18n::tr(people::cutName(v.slot, v.garment.style)))
                        : format("{} {}", v.quantity, i18n::tr(name(v.good))),
           cream);
    button(
        {280, 745, 111, 32}, "Recall", [this, id = r->id] { command({Verb::Stop, 0, 0, {}, {id}}); }, false,
        "Cancel the errand and return reserved goods");
  } else {
    g.text(42, 728, "Right-click an item to manage it.", muted, Font::Tiny);
    button({42, 746, 167, 35}, "Resident", [this] { setPage(Page::Residents); });
    button({222, 746, 169, 35}, home ? "Personal items" : "Family chest",
           [this, home] { stores(home ? Store::Personal : Store::Home); });
  }
  auto &menu = bag.menu;
  if (!menu.active())
    return;
  auto found = std::ranges::find_if(rows, [&](Row row) {
    return row.good == menu.good && menu.serial == (row.item ? row.item->serial : 0);
  });
  if (found == rows.end() || r->id != menu.resident || family.house != menu.house) {
    menu = {};
    return;
  }
  itemMenu(*r, found->n, found->item);
}

void Council::itemMenu(const Resident &r, int count, const Item *garment) {
  using enum Allocation;
  const auto &w = world();
  const auto &t = town();
  const auto &f = t.families[r.family];
  auto &menu = bag.menu;
  Resource item = menu.good;
  const auto &m = t.market;
  float y = std::clamp(menu.y - 98, 143.f, g.height - 500);
  bag.popover = {425, y, 339, 367};
  panel(bag.popover, false);
  hit(bag.popover, [] {});
  button({720, y + 13, 29, 29}, "x", [this] { bag.menu = {}; }, false, "Close");
  bool available = !r.visit.active() && !r.fitting;
  auto who = residentName(r.id);
  auto note = [&](float dy, std::string_view s, Colour tint = muted) {
    g.text(445, y + dy, s, tint, Font::Tiny);
  };
  if (garment) {
    auto slot = Garment(int(item) - int(Resource::Hat));
    auto style = garment->style;
    bool stored = bag.store == Store::Home;
    bool fits = style.fits(people::bodyFor(w.personSeed(r.id)));
    g.portrait(portraits::garment(slot, style), {473, y + 51}, 72);
    g.text(520, y + 34, people::cutName(slot, style), cream, Font::Button);
    g.text(520, y + 59, format("{}  /  {}", i18n::tr(people::name(style.fit)), i18n::tr(people::name(style.tier))), gold,
           Font::Body);
    note(104, format("{}   /   {}", i18n::tr(people::name(style.dye)), i18n::tr(people::name(style.pattern))), cream);
    note(134, i18n::trf("Condition   {}%", garment->condition));
    g.rect({446, y + 152, 296, 6}, blue);
    g.rect({446, y + 152, 2.96f * garment->condition, 6}, garment->condition < 25 ? red : green);
    note(189, garment->maker ? i18n::trf("Made by {}     #{}", residentName(garment->maker), garment->serial)
                             : i18n::trf("Family clothing     #{}", garment->serial));
    note(216, stored ? i18n::trf("In the chest of household {}", f.id) : i18n::trf("Worn by {}", who), cream);
    if (stored) {
      button(
          {445, y + 244, 299, 40},
          fits ? i18n::trf("Change at home   /   {}", who) : std::string(i18n::tr("Choose a resident of the same fit")),
          [this, slot, serial = garment->serial, id = r.id, house = f.house] {
            Command c{Verb::SwapGarment, int(slot), 0, {}, {id, house}};
            c.serial = serial;
            command(std::move(c));
            bag.menu = {};
          },
          available && fits, "The resident goes inside to exchange the two garments", available && fits);
    } else
      button(
          {445, y + 244, 299, 40}, "View family chest", [this] { stores(Store::Home); }, false,
          "Inspect spare garments");
    button({445, y + 298, 299, 40}, "Visit the tailor", [this, slot] { outfit(slot); }, !stored);
    return;
  }
  g.portrait(int(item), {470, y + 45}, 62);
  g.text(513, y + 32, name(item), cream, Font::Button);
  g.text(513, y + 58, i18n::trf("{} available", count), gold, Font::Body);
  auto *box = t.chest(f.house);
  int space = box && w.valid(f.house)
                  ? chestLimit(w.objects[f.house].kind) - box->used() - t.reservedSpace(f.house)
                  : 0;
  int cap = std::clamp(count, 1, 108);
  menu.quantity = std::clamp(menu.quantity, 1, cap);
  auto alter = [this, cap](int n) { bag.menu.quantity = std::clamp(bag.menu.quantity + n, 1, cap); };
  int n = menu.quantity, coins = n * m.price[item];
  g.text(445, y + 105, "Quantity", muted);
  stepper({533, y + 88, 144, 34}, std::to_string(n), [alter] { alter(-1); }, [alter] { alter(1); });
  button(
      {686, y + 88, 58, 34}, "All", [this, cap] { bag.menu.quantity = cap; }, n == cap,
      "Up to 108 goods per errand");
  bool townStock = bag.store == Store::Town;
  bool inChest = bag.store == Store::Home;
  bool base = w.valid(side().base) && w.objects[side().base].complete();
  bool buy = m.open && f.coins - coins >= (item == Resource::Food ? 0 : 4);
  bool sell = m.open && n <= m.wanted[item] && side().stock[3] - coins >= m.goal[Resource::Gold];
  auto action = [&](int row, Allocation mode, std::string text, bool ok, std::string_view hint) {
    bool enabled = available && count >= n && ok;
    button(
        {445, y + 144 + 49.f * row, 299, 40}, text,
        [this, id = r.id, house = f.house, item, n, mode] {
          command({Verb::Allocate, int(item), int(mode), {}, {id, house}, false, n});
          bag.menu = {};
        },
        row == 0 && enabled, hint, enabled);
  };
  if (townStock) {
    action(0, Grant, i18n::trf("Allocate to {}", who), base, "Collect a free grant at the town centre");
    action(1, ProvisionHome, i18n::trf("Send to household {}", f.id), base && box && space >= n,
           "Collect at the town centre and deliver to the family chest");
    if(!armament(item))action(2, Buy, i18n::trf(coins == 1 ? "Buy for {} coin" : "Buy for {} coins", coins), buy,
           "Buy at the market using the family purse");
  } else if (inChest) {
    action(0, Withdraw, i18n::trf("Collect for {}", who), true, "Enter the house and collect the goods");
    if (item == Resource::Food || item == Resource::Wood)
      action(1, StockPantry, item == Resource::Food ? "Put in the pantry" : "Set aside for the fire", true,
             "Transfer from the chest to household supplies");
  } else {
    action(0, Deposit, i18n::trf("Store at household {}", f.id), box && space >= n,
           "Return home and place in the private chest");
    int levy=town().market.office.tax(item,coins);
    action(1, Sell, levy?i18n::trf("Sell for {} after {} tax",coins-levy,levy):i18n::trf(coins == 1 ? "Sell for {} coin" : "Sell for {} coins", coins), sell,
           "The town buys up to the current shortage");
  }
  if(improvised(item)&&!townStock&&!inChest){
    button({445,y+242,299,40},item==Resource::Stick?"Take up club":"Fill stone pouch",[this,id=r.id,item]{
      selected={id};setPage(Page::Orders);
      field(FieldOrder::Arm,{},int(item==Resource::Stick?FieldRole::Club:FieldRole::Thrower));
    },false,"Leave work and use this item. Standing down returns it to the bag.",canDirect(r.id)&&count>0);
  }else if(armament(item)){
    button({445,y+242,299,40},"Equipment & loans",[this,item]{article=item;setPage(Page::Armoury);},false,
           "Wear, put away, borrow or return an individual item.");
  }else if (!townStock)
    button({445, y + 242, 299, 40}, "View town stock", [this] { stores(Store::Town); });
  if (!available) {
    note(308, r.fitting ? "A fitting is in progress." : "Finish the current errand first.", gold);
    note(333, "Reserved items cannot be spent again.");
  } else {
    note(306,
         box ? i18n::trf("{} spaces in the chest   /   {} coins", space, f.coins)
             : std::string(i18n::tr("A home is needed for storage.")),
         cream);
    note(333, townStock && !base ? std::string(i18n::tr("Complete the town centre for allocations."))
              : !m.open ? std::string(i18n::tr("Finish a market to buy or sell."))
                        : i18n::trf(m.price[item] == 1 ? "Town needs {}   /   {} coin each" : "Town needs {}   /   {} coins each", m.wanted[item], m.price[item]));
  }
}
} // namespace battle::rts
