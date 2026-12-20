#include "council.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
struct HouseholdNotice {
  std::string_view text;
  Colour colour;
};
HouseholdNotice needs(const Family &f, const HouseholdStock &stock) {
  if (!f.house)
    return {"Needs a home", gold};
  if (f.hunger)
    return {"Missing meals", red};
  if (f.cold)
    return {"Needs heat", red};
  if (stock.meals.incoming || stock.fuel.incoming)
    return {"On the way", muted};
  if (stock.meals.stored < stock.people)
    return {"Low on food", gold};
  if (f.memory > 25)
    return {"Fears a raid", gold};
  return {"Settled", green};
}
} // namespace
void Council::openFamily(int id, bool civic) {
  showCivic = civic;
  familyId = id;
  setPage(Page::Households);
}
void Council::households() {
  const auto &w = world();
  const auto &t = town();
  auto stocks = t.provisions(w);
  if (familyId == -1 && !t.families.empty()) {
    const auto it = std::ranges::find_if(t.families, [](const Family &f) { return f.civic.duty; });
    familyId = showCivic && it != t.families.end() ? it->id : t.families.front().id;
  }
  if (auto *f = t.household(familyId)) {
    if (showCivic)
      civicRecord(*f, stocks[f - t.families.data()]);
    else
      familyDetail(*f, stocks[f - t.families.data()]);
    return;
  }
  familyId = 0;
  showCivic = false;
  heading("Households", Mark::House, 703);
  int housed = 0, hungry = 0, cold = 0;
  for (auto &f : t.families) {
    housed += w.valid(f.house);
    hungry += f.hunger > 0;
    cold += f.cold > 0;
  }
  g.label(42, 191, i18n::trf("{} OF {} HOUSED", housed, t.families.size()));
  g.text(391, 191, i18n::trf("{} hungry   {} cold", hungry, cold), hungry || cold ? red : green, Font::Bold,
         Aln::Right);
  const int issue = warIssue();
  const bool voting = issue >= 0 && t.war.demand[issue].shortage() &&
                      (t.war.demand[issue].pressure || t.war.demand[issue].support);
  if (voting) {
    g.text(42, 217,
           i18n::trf("{}   /   Families back war at {}% pressure.", i18n::tr(name(warGoods[issue])), warSupport), gold,
           Font::Tiny);
    hit({42, 204, 349, 26}, [this] { setPage(Page::War); }, "Review the petition in the war council");
  } else
    g.text(42, 217, "Choose a family to manage its pantry and spending.", muted, Font::Tiny);
  int n = int(t.families.size());
  int pages = std::max(1, (n + 4) / 5);
  familyPage = std::clamp(familyPage, 0, pages - 1);
  for (int k = 0; k < 5 && familyPage * 5 + k < n; ++k) {
    int at = familyPage * 5 + k;
    auto &f = t.families[at];
    auto &state = stocks[at];
    const bool home = w.valid(f.house);
    float y = 236.f + k * 88;
    Box card{42, y, 349, 81};
    g.rect(card, card.has(mouse) ? light : 0x1a2b30, .97f);
    g.fade(card, blue, .52f, false);
    g.border(card, card.has(mouse) ? gold : line, .54f);
    g.mark(Mark::House, {63, y + 20}, 22, home ? gold : dim);
    auto title = home ? objectName(w.objects[f.house].kind) : std::string(i18n::tr("Family"));
    const auto titleText = format("{} {}", title, f.id);
    const bool civic = t.leader.serial || f.civic.duty;
    const float room = voting || civic ? 131.f : 195.f;
    const auto font = g.length(titleText, Font::Bold) > room ? Font::Tiny : Font::Bold;
    g.text(83, y + 19, fit(titleText, room, font), cream, font);
    if (voting && !f.civic.duty) {
      const int pressure = f.grievance[issue];
      const bool backs = pressure >= warSupport;
      g.mark(backs ? Mark::Swords : Mark::Flag, {228, y + 20}, 18, backs ? red : dim);
      g.text(241, y + 19, format("{}%", pressure), backs ? red : muted, Font::Tiny);
    } else if (civic) {
      g.text(218, y + 19, f.civic.duty ? std::string(i18n::tr("Duty owed")) : i18n::trf("Trust {}%", f.civic.trust),
             f.civic.duty         ? red
             : f.civic.trust < 50 ? gold
                                  : muted,
             Font::Tiny);
    }
    const auto notice = needs(f, state);
    g.text(380, y + 19, notice.text, notice.colour, Font::Tiny, Aln::Right);
    g.mark(Mark::Person, {62, y + 55}, 19, muted);
    g.text(78, y + 55, std::to_string(state.people), cream, Font::Bold);
    auto item = [&](float x, Resource resource, int stored, int incoming) {
      g.portrait(int(resource), {x, y + 54}, 34);
      g.text(x + 20, y + 55, std::to_string(stored), cream, Font::Bold);
      if (incoming)
        g.text(x + 44, y + 55, format("+{}", incoming), green, Font::Tiny);
    };
    item(126, Resource::Food, state.meals.stored, state.meals.incoming);
    item(220, Resource::Wood, state.fuel.stored, state.fuel.incoming);
    item(313, Resource::Gold, f.coins, 0);
    hit(
        card, [this, id = f.id] { openFamily(id); },
        "People, food, firewood and coins. Green amounts are on the way.",
        [this, home = f.house] {
          if (world().valid(home)) {
            follow = false;
            site = home;
            centre(world().objects[home].p);
          }
        });
  }
  if (!n)
    g.text(217, 310, "No households remain.", muted, Font::Body, Aln::Middle);
  button({42, 683, 60, 32}, "<", [this] { --familyPage; }, false, "Previous families", familyPage > 0);
  button({331, 683, 60, 32}, ">", [this] { ++familyPage; }, false, "Next families", familyPage + 1 < pages);
  g.text(216, 699, i18n::trf("Page {} of {}", familyPage + 1, pages), muted, Font::Body, Aln::Middle);
  button({42, 734, 170, 39}, "Plan a home", [this] {
    projectGroup = 0;
    setPage(Page::Projects);
  });
  button({222, 734, 169, 39}, "Manage fields", [this] { setPage(Page::Fields); });
}

void Council::civicRecord(const Family &f, const HouseholdStock &stock) {
  const auto &t = town();
  const auto &l = t.leader;
  const auto &a = f.civic;
  const int n = int(t.families.size()), at = int(&f - t.families.data());
  auto move = [&t, at, n](int direction, bool owing) {
    for (int d = 1; d < n; ++d) {
      const auto &next = t.families[(at + d * direction + n) % n];
      if (!owing || next.civic.duty)
        return next.id;
    }
    return 0;
  };
  heading("Family record", Mark::Laurel, 703);
  button(
      {42, 177, 164, 33}, "Household", [this, id = f.id] { openFamily(id); }, false,
      "Return to food, heating and savings");
  button(
      {216, 177, 175, 33}, "Town leader", [this] { setPage(Page::Leader); }, false,
      "Review the town's policy");

  int before = move(-1, false), after = move(1, false);
  button(
      {42, 223, 32, 34}, "<", [this, before] { openFamily(before, true); }, false, "Previous family",
      before != 0);
  button(
      {359, 223, 32, 34}, ">", [this, after] { openFamily(after, true); }, false, "Next family",
      after != 0);
  auto home = world().valid(f.house) ? objectName(world().objects[f.house].kind) : std::string(i18n::tr("Family"));
  g.text(216, 240, format("{} {}", home, f.id), cream, Font::Button, Aln::Middle);
  auto colour = a.unhappy() ? red : a.trust >= 50 ? green : gold;
  g.label(42, 281, "TRUST");
  g.text(391, 281,
         format("{}    /    {}%",
                i18n::tr(a.unhappy()     ? "Discontented"
                : a.trust >= 50 ? "Supportive"
                                : "Doubtful"),
                a.trust),
         colour, Font::Bold, Aln::Right);
  g.rect({42, 294, 349, 5}, blue);
  g.rect({42, 294, 349.f * a.trust / 100, 5}, colour);
  g.text(42, 318,
         a.unhappy() ? "They favour more time for their own household."
                     : "Below 40% they take more time for personal work.",
         muted, Font::Tiny);

  divider(337);
  g.mark(Mark::Coin, {53, 360}, 21, gold);
  g.label(72, 360, "HOUSEHOLD MONEY");
  g.text(391, 360, i18n::trf("{} in purse", f.coins), gold, Font::Bold, Aln::Right);
  auto coins = [](int value) { return i18n::trf(value == 1 ? "{} coin" : "{} coins", value); };
  label(391, "Goal rewards earned", coins(a.rewards), green);
  label(420, "Income tax paid", coins(a.taxes));
  label(449, "Fines paid", coins(a.fines), a.fines ? red : cream);
  const int tax = a.levy / 100;
  const int due = std::min(tax, f.spareCoins(stock.people, t.foodPrice));
  label(478, "Tax if collected now", coins(due), gold);
  hit({42, 462, 349, 31}, {},
      i18n::trf("Accrued {}.{:02} coins. The next meal and household savings are protected.", tax,
             a.levy % 100));
  const int ticks = Community::day - world().tick % Community::day;
  g.text(42, 504,
         a.waived ? i18n::trf("Collection in {} s. {} waived so far.", (ticks + tickRate - 1) / tickRate,
                           coins(a.waived))
                  : i18n::trf("Collection in {} s. Savings and food come first.",
                           (ticks + tickRate - 1) / tickRate),
         muted, Font::Tiny);

  divider(525);
  g.label(42, 550, "COMPULSORY WORK");
  const bool working = std::ranges::any_of(
      t.adults, [&](const Resident &r) { return r.family == at && r.agreement.conscripted; });
  g.text(391, 550,
         working  ? "Serving now"
         : a.duty ? "One shift owed"
                  : "No duty owed",
         a.duty ? gold : green, Font::Bold, Aln::Right);
  label(582, "Refusals", std::to_string(a.refusals));
  label(611, "Extra shifts served", std::to_string(a.served));
  label(640, "Pardons", std::to_string(a.pardoned));
  const int wait = std::max(0, (a.nextCall - world().tick + tickRate - 1) / tickRate);
  g.text(42, 675,
         wait ? i18n::trf("No further summons for {} s.", wait) : std::string(i18n::tr("One summons per family each day at most.")),
         muted, Font::Tiny);
  if (a.duty)
    g.text(42, 699,
           working ? "A pardon leaves this shift paid and voluntary."
                   : "A pardon cancels this family's extra shift.",
           cream, Font::Tiny);
  else if (f.hunger || f.cold || !f.house)
    g.text(42, 699, "Meeting basic needs helps restore trust.", gold, Font::Tiny);
  int owing = move(1, true);
  button(
      {42, 730, 170, 40}, "Pardon family",
      [this, id = f.id, serial = l.serial] {
        if (!playing() || page != Page::Households || familyId != id || !showCivic)
          return;
        Command cmd{Verb::Leadership, int(LeadershipOrder::Pardon), id};
        cmd.serial = serial;
        command(cmd);
      },
      bool(a.duty), "Pardon this household only",
      a.duty && l.resident && !world().finished() && side().defeated < 0);
  button(
      {221, 730, 170, 40}, owing ? "Next duty" : "All families",
      [this, owing] { openFamily(owing, owing != 0); }, false,
      owing ? "Another family with a duty" : "Return to all households");
}

void Council::familyDetail(const Family &f, const HouseholdStock &stock) {
  const auto &w = world();
  const auto &t = town();
  bool housed = w.valid(f.house);
  auto house = housed ? objectName(w.objects[f.house].kind) : std::string(i18n::tr("Family"));
  heading(format("{} {}", house, f.id), Mark::House, 703);
  button({42, 177, 98, 33}, "Families", [this] { openFamily(0); }, false, "Return to all households");
  const int issue = warIssue();
  if (issue >= 0 && t.war.demand[issue].shortage() && f.grievance[issue]) {
    const bool backs = f.grievance[issue] >= warSupport;
    g.mark(backs ? Mark::Swords : Mark::Flag, {164, 194}, 22, backs ? red : gold);
    g.text(183, 194, format("{}   {}%", i18n::tr(name(warGoods[issue])), f.grievance[issue]), backs ? red : gold,
           Font::Tiny);
    hit(
        {146, 177, 118, 33}, [this] { setPage(Page::War); },
        i18n::trf("Pressure {}%. {} Open the war council.", f.grievance[issue],
               i18n::tr(backs ? "This family backs a campaign." : "This family has yet to back a campaign.")));
  }
  const auto notice = needs(f, stock);
  g.text(391, 194, notice.text, notice.colour, Font::Bold, Aln::Right);
  std::string adults;
  int first = 0;
  for (auto &r : t.adults)
    if (t.families[r.family].id == f.id) {
      if (!first)
        first = r.id;
      if (!adults.empty())
        adults += ", ";
      adults += residentName(r.id);
    }
  if (adults.empty())
    adults = std::string(i18n::tr("No adults"));
  if (g.length(adults, Font::Bold) > 235.f)
    adults = i18n::trf("{} adults", stock.people - int(f.children.size()));
  g.text(42, 235, adults, cream, Font::Bold);
  g.text(391, 235, i18n::trf("{} {}", f.children.size(), i18n::tr(f.children.size() == 1 ? "child" : "children")), muted,
         Font::Body, Aln::Right);
  if (first)
    hit({42, 215, 349, 40}, [this, first] { pick(first); }, "View a resident");
  divider(258);
  auto supply = [&](float y, Resource item, const Provision &p) {
    g.portrait(int(item), {63, y}, 45);
    g.text(96, y - 9, item == Resource::Food ? "Meals at home" : "Firewood", cream, Font::Bold);
    g.text(391, y - 9, format("{} / {}", p.stored, p.goal), p.stored >= p.goal ? green : gold, Font::Bold,
           Aln::Right);
    g.text(96, y + 14,
           i18n::trf("{} incoming    {} personal    {} needed", p.incoming, p.personal, p.shortage()), muted,
           Font::Tiny);
    g.rect({96, y + 31, 295, 3}, blue);
    if (p.goal) {
      float scale = 295.f / p.goal;
      g.rect({96, y + 31, scale * std::min(p.stored + p.incoming, p.goal), 3}, brass);
      g.rect({96, y + 31, scale * std::min(p.stored, p.goal), 3}, green);
    }
  };
  supply(296, Resource::Food, stock.meals);
  supply(364, Resource::Wood, stock.fuel);
  g.portrait(int(Resource::Gold), {63, 430}, 41);
  g.text(96, 423, "Family purse", cream, Font::Bold);
  g.text(391, 423, i18n::trf("{} coins", f.coins), gold, Font::Bold, Aln::Right);
  if (t.leader.serial || f.civic.duty || f.civic.levy) {
    g.text(96, 445, i18n::trf("{} held for orders", stock.held), muted, Font::Tiny);
    const auto trust = format("{}    {}%   >", i18n::tr(f.civic.duty ? "Duty owed" : "Trust"), f.civic.trust);
    g.text(391, 445, trust, f.civic.duty ? red : f.civic.trust < 50 ? gold : green, Font::Tiny, Aln::Right);
    hit(
        {230, 432, 161, 29}, [this, id = f.id] { openFamily(id, true); },
        "Open this family's tax, reward and duty record.");
  } else
    g.text(96, 445, i18n::trf("{} coins held for orders", stock.held), muted, Font::Tiny);
  divider(467);
  if (housed) {
    auto adjust = [this, id = f.id, home = f.house](HouseRule key, int value) {
      Command order{Verb::Household, int(key), value, {}, {home}};
      order.serial = id;
      command(order);
    };
    auto control = [&](float y, std::string_view label, HouseRule key, int value, int low, int high) {
      g.text(42, y, label, muted);
      stepper(
          {246, y - 16, 145, 32}, std::to_string(value), [=] { adjust(key, std::max(low, value - 1)); },
          [=] { adjust(key, std::min(high, value + 1)); });
    };
    control(496, "Meals per person", HouseRule::Meals, f.policy.meals, 1, 4);
    control(539, "Nights of firewood", HouseRule::Fuel, f.policy.fuel, 0, 3);
    control(582, "Keep in savings", HouseRule::Savings, f.policy.savings, 0, 20);
    g.label(42, 624, "HOUSEHOLD TRADE");
    for (int i = 0; i < 3; i++)
      button(
          {42 + 118.f * i, 643, 112, 34}, std::array{"Buy & sell", "Buy only", "Self supply"}[i],
          [adjust, i] { adjust(HouseRule::Trade, i); }, int(f.policy.trade) == i);
    g.text(42, 699,
           f.policy.trade == Shopping::Closed ? "The family relies on its own goods and pay."
                                              : "An urgent meal can draw on savings.",
           muted, Font::Tiny);
    button({42, 733, 169, 39}, "Locate", [this, id = f.house] {
      if (world().valid(id)) {
        site = id;
        follow = false;
        centre(world().objects[id].p);
      }
    });
    button(
        {222, 733, 169, 39}, "Open chest",
        [this, first, id = f.house] {
          if (first)
            pick(first);
          stores(Store::Home, id);
        },
        true, {}, first != 0);
  } else {
    g.text(42, 507, "This family needs a home.", gold, Font::Bold);
    g.text(42, 538, "A home provides a chest and a hearth.", muted);
    button(
        {42, 581, 349, 39}, "Plan a home",
        [this] {
          projectGroup = 0;
          setPage(Page::Projects);
        },
        true);
  }
}
} // namespace battle::rts
