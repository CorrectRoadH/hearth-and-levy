#include "council.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
std::string needs(const Family &f, const HouseholdStock &stock) {
  if (!f.house)
    return "Needs a home";
  if (f.hunger)
    return "Missing meals";
  if (f.cold)
    return "Needs heat";
  if (stock.meals.incoming || stock.fuel.incoming)
    return "On the way";
  if (stock.meals.stored < stock.people)
    return "Low on food";
  if (f.memory > 25)
    return "Fears a raid";
  return "Settled";
}
} // namespace
void Council::openFamily(int id) {
  familyId = id;
  setPage(Page::Households);
}
void Council::households() {
  const auto &w = world();
  const auto &t = town();
  auto stocks = t.provisions(w);
  if (familyId == -1 && !t.families.empty())
    familyId = t.families.front().id;
  if (auto *f = t.household(familyId)) {
    familyDetail(*f, stocks[f - t.families.data()]);
    return;
  }
  familyId = 0;
  heading("Households", Mark::House, 703);
  int housed = 0, hungry = 0, cold = 0;
  for (auto &f : t.families) {
    housed += w.valid(f.house);
    hungry += f.hunger > 0;
    cold += f.cold > 0;
  }
  g.label(42, 191, format("{} OF {} HOUSED", housed, t.families.size()));
  g.text(391, 191, format("{} hungry   {} cold", hungry, cold), hungry || cold ? red : green, Font::Bold,
         Aln::Right);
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
    auto title = home ? objectName(w.objects[f.house].kind) : "Family";
    g.text(83, y + 19, format("{} {}", title, f.id), cream, Font::Bold);
    g.text(380, y + 19, needs(f, state),
           f.hunger || f.cold ? red
           : home             ? green
                              : gold,
           Font::Tiny, Aln::Right);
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
  g.text(216, 699, format("Page {} of {}", familyPage + 1, pages), muted, Font::Body, Aln::Middle);
  button({42, 734, 170, 39}, "Plan a home", [this] {
    projectGroup = 0;
    setPage(Page::Projects);
  });
  button({222, 734, 169, 39}, "Manage fields", [this] { setPage(Page::Fields); });
}

void Council::familyDetail(const Family &f, const HouseholdStock &stock) {
  const auto &w = world();
  const auto &t = town();
  bool housed = w.valid(f.house);
  auto house = housed ? objectName(w.objects[f.house].kind) : "Family";
  heading(format("{} {}", house, f.id), Mark::House, 703);
  button({42, 177, 98, 33}, "Families", [this] { openFamily(0); }, false, "Return to all households");
  g.text(391, 194, needs(f, stock), f.hunger || f.cold ? red : gold, Font::Bold, Aln::Right);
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
    adults = "No adults";
  if (g.length(adults, Font::Bold) > 235.f)
    adults = format("{} adults", stock.people - int(f.children.size()));
  g.text(42, 235, adults, cream, Font::Bold);
  g.text(391, 235, format("{} {}", f.children.size(), f.children.size() == 1 ? "child" : "children"), muted,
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
           format("{} incoming    {} personal    {} needed", p.incoming, p.personal, p.shortage()), muted,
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
  g.text(391, 423, format("{} coins", f.coins), gold, Font::Bold, Aln::Right);
  g.text(96, 445, format("{} coins held for orders", stock.held), muted, Font::Tiny);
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
