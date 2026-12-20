#include "council.hpp"
#include "item_art.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
constexpr Colour dyes[]{0xe9d7ab, 0xb24f3e, 0x496e9c, 0x76855a, 0xc88c38, 0x884d71, 0x835239};
}

void Council::outfit(people::Slot slot) {
  auto *r = person();
  if (!r)
    return;
  fittingResident = r->id;
  draft = {slot, r->clothes[int(slot)].style};
  if (r->want.slot == slot)
    draft = r->want;
  setPage(Page::Clothing);
}

void Council::clothing() {
  auto *r = person();
  auto &t = town();
  heading("Clothing", Mark::Person, 702);
  if (!r) {
    g.text(42, 198, "No resident available.", muted);
    return;
  }
  using people::Slot;
  if (r->id != fittingResident || !draft.active())
    outfit(r->want.active() ? r->want.slot : Slot::Shirt);
  auto &s = draft.style;
  const auto slot = draft.slot;
  residentPicker(*r, 179);
  for (int i = 0; i < people::garmentCount; i++) {
    auto which = Slot(i);
    button(
        {42 + i * 88.f, 228, 85, 34}, people::name(which), [this, which] { outfit(which); }, slot == which,
        "Choose which piece to make");
  }
  const Item &worn = r->clothes[int(slot)];
  g.portrait(portraits::garment(slot, s), {93, 319}, 93);
  g.text(151, 293, people::cutName(slot, s), cream, Font::Heading);
  g.text(151, 321,
         i18n::trf(t.textiles.demand[int(slot)] == 1 ? "{}    /    {} order" : "{}    /    {} orders",
                   i18n::tr(people::name(s.fit)), t.textiles.demand[int(slot)]),
         gold);
  g.text(151, 348, i18n::trf("Wearing {}   {}%", i18n::tr(people::cutName(slot, worn.style)), worn.condition), muted,
         Font::Tiny);
  divider(374);
  auto choice = [this](float y, std::string_view title, std::string_view value, auto toggle) {
    g.text(42, y, title, muted);
    stepper({166, y - 15, 225, 31}, value, [toggle] { toggle(-1); }, [toggle] { toggle(1); });
  };
  choice(401, "Cut", people::cutName(slot, s), [this](int d) {
    auto &cut = draft.style.cut;
    cut = uint8_t((int(cut) + d + 3) % 3);
  });
  choice(441, "Quality", people::name(s.tier), [this](int d) {
    auto &tier = draft.style.tier;
    tier = people::Quality((int(tier) + d + 3) % 3);
  });
  choice(481, "Pattern", people::name(s.pattern), [this](int d) {
    auto &p = draft.style.pattern;
    p = people::Pattern((int(p) + d + 4) % 4);
  });
  g.text(42, 526, people::name(s.dye), muted);
  for (int i = 0; i < int(people::Dye::Count); ++i) {
    Box box{166 + i * 33.f, 510, 28, 30};
    auto dye = people::Dye(i);
    g.rect(box.inset(3), dyes[i]);
    g.border(box, dye == s.dye ? gold : box.has(mouse) ? cream : line, 1, dye == s.dye ? 2.f : 1.f);
    hit(box, [this, dye] { draft.style.dye = dye; }, people::name(dye));
  }
  divider(554);
  auto cost = recipe(draft);
  int price = priceOf(t, draft);
  float x = 42;
  bool materials = true;
  for (auto key : goods)
    if (cost[key]) {
      int have = t.balance(side(), key);
      bool ok = have >= cost[key];
      materials &= ok;
      g.portrait(int(key), {x + 17, 585}, 38);
      g.text(x + 39, 584, format("{} {}", cost[key], i18n::tr(name(key))), ok ? cream : red, Font::Tiny);
      hit(
          {x, 562, 113, 44},
          [this, key] {
            good = key;
            setPage(Page::Market);
          },
          i18n::trf("{} in town stores. View market demand.", have));
      x += 116;
    }
  g.text(42, 621, i18n::trf("{} coins", price), gold, Font::Bold);
  g.text(391, 621, i18n::trf("{} available after meals", r->budget), r->budget >= price ? green : muted,
         Font::Body, Aln::Right);
  auto &visit = r->visit;
  bool locked = r->fitting || visit.changing();
  bool same = draft == r->preferenceOrder;
  std::string status = visit.changing()                              ? "Changing clothes"
                       : r->fitting                                  ? "The tailor is sewing"
                       : !t.market.open                              ? "Waiting for a market"
                       : !world().count(session.local, Kind::Tailor) ? "Waiting for a tailor"
                       : price > r->budget                           ? "Saving for this order"
                       : !materials                                  ? "Waiting for materials"
                                                                     : "Materials available";
  g.text(42, 654, status, locked ? green : cream);
  std::string current = r->want.active() ? i18n::trf("Wanted   /   {} {}", i18n::tr(people::name(r->want.style.tier)),
                                                  i18n::tr(people::cutName(r->want.slot, r->want.style)))
                                         : std::string(i18n::tr("No outstanding order"));
  g.text(42, 678, current, muted, Font::Tiny);
  button(
      {42, 700, 202, 38},
      same                          ? "Order requested"
      : r->preferenceOrder.active() ? "Replace order"
                                    : "Request garment",
      [this, id = r->id, request = draft] {
        command({Verb::Commission, int(request.slot), 0, {}, {id}, false, 0, request.style});
      },
      !same && !locked, "Set a preference. The household pays when the tailor starts.", !locked && !same);
  button(
      {253, 700, 138, 38}, "Automatic",
      [this, id = r->id] { command({Verb::ClearCommission, 0, 0, {}, {id}}); }, false,
      "Let the resident choose clothing", !locked && r->preferenceOrder.active());
  button(
      {42, 746, 169, 34}, "Family chest", [this] { stores(Store::Home); }, false,
      "Change into a stored garment");
  button({222, 746, 169, 34}, "Workshops", [this] {
    projectGroup = 1;
    setPage(Page::Projects);
  });
}
} // namespace battle::rts
