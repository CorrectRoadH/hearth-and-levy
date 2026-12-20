#include "council.hpp"
#include "item_art.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
void Council::skills() {
  heading("Life Skills", Mark::Laurel, 703);
  auto *r = person();
  if (!r) {
    g.text(42, 196, "No resident available.", muted);
    return;
  }
  residentPicker(*r, 180);
  auto &f = town().families[r->family];
  auto &s = r->skills;
  auto &limits = world().config.skills;
  int fromParents = 0, children = 0;
  for (auto n : s.inherited)
    fromParents += n;
  for (auto &c : f.children)
    children += c.skills.total();
  g.label(42, 243, i18n::trf("{} OF {} RANKS", s.total(), limits.total));
  g.text(391, 243, i18n::trf("{} inherited", fromParents), green, Font::Tiny, Aln::Right);
  static constexpr const char *jobs[]{"Sheep, food, planting and cooking",
                                      "Building and repair",
                                      "Timber gathering",
                                      "Quarrying and mining",
                                      "Weaving, tanning and tailoring",
                                      "Forging armour",
                                      "Trade journeys",
                                      "Scouting and watch duty"};
  for (int i = 0; i < skillCount; i++) {
    float y = 285 + 47.f * i;
    Box row{40, y - 22, 352, 44};
    bool current = skillFor(r->job) == Skill(i);
    g.rect(row, current ? light : blue, current ? .81f : row.has(mouse) ? .59f : .32f);
    g.portrait(portraits::skill(Skill(i)), {64, y}, 42);
    g.text(92, y - 5, name(Skill(i)), current ? gold : cream, Font::Bold);
    float start = 300.f - 15.f * limits.perSkill;
    for (int n = 0; n < limits.perSkill; n++) {
      Box rank{start + n * 15, y - 12, 11, 13};
      if (n < s.rank[i])
        g.rect(rank, n < s.inherited[i] ? green : gold);
      else
        g.border(rank, brass, .6f);
    }
    g.text(380, y - 5, format("+{}%", 7 * s.rank[i]), s.rank[i] ? gold : dim, Font::Bold, Aln::Right);
    g.rect({92, y + 11, 286, 3}, dim, .22f);
    g.rect({92, y + 11, s.practice[i] * 2.86f, 3}, green);
    hit(
        row, [] {},
        i18n::trf("{}   /   {}% practice   /   {} inherited", i18n::tr(jobs[i]), s.practice[i], s.inherited[i]));
  }
  g.text(42, 658, i18n::trf("Each parent has a {}% chance to pass on", limits.chance), muted, Font::Tiny);
  g.text(42, 677, "one rank. Inherited ranks count toward the cap.", muted, Font::Tiny);
  g.text(42, 712,
         i18n::trf("{} {}   /   {} {} inherited", f.children.size(),
                i18n::tr(f.children.size() == 1 ? "child" : "children"), children, i18n::tr(children == 1 ? "rank" : "ranks")),
         cream, Font::Body);
  button({42, 741, 168, 38}, "Resident", [this] { setPage(Page::Residents); });
  button({222, 741, 169, 38}, "Family chest", [this] { stores(Store::Home); });
}
} // namespace battle::rts
