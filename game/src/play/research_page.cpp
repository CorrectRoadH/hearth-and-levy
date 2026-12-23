#include "council.hpp"

namespace battle::rts {
using namespace ink;
using std::format;

// The last shelf of the project book: what the town can learn, what it
// costs and how far the workshops are.
void Council::researchPage() {
  const auto& w = world();
  const auto& mine = side();
  for (int i = 0; i < techs; ++i) {
    const auto what = Tech(i);
    const auto& entry = research(what);
    const Box row{38, 215 + i * 64.f, 357, 60};
    const bool known = mine.has(what), busy = mine.pending >> i & 1;
    const bool chartered = !needsCharter(what) || mine.has(Tech::Town);
    const int workshop = w.nearest(session.local, mine.capital, entry.site);
    const bool ready = chartered && workshop;
    g.rect(row, blue, known ? .5f : .28f);
    g.text(row.x + 10, row.y + 15, entry.name, known ? green : ready || busy ? cream : muted, Font::Bold);
    g.text(row.x + 10, row.y + 33, entry.description, muted, Font::Tiny);
    if (known) {
      g.mark(Mark::Check, {row.x + 333, row.y + 30}, 19, green);
      g.text(row.x + 10, row.y + 49, "In use", green, Font::Tiny);
      continue;
    }
    if (busy) {
      int left = 0, before = 0;
      for (int id : w.structures) {
        int ahead = 0;
        for (const auto& item : w.objects[id].queue) {
          if (w.objects[id].owner == session.local && item.upgrade == what)
            left = item.remaining, before = ahead;
          ahead += item.remaining;
        }
      }
      const int whole = entry.seconds * tickRate;
      g.text(row.x + 10, row.y + 49, before ? "Next in line" : format("{} s left", (left + tickRate - 1) / tickRate), gold, Font::Tiny);
      const Box bar{row.x + 84, row.y + 46, 164, 6};
      g.rect(bar, dark, .9f);
      g.rect({bar.x, bar.y, bar.w * (1.f - float(left) / float(whole)), bar.h}, gold);
      button({row.x + 264, row.y + 14, 84, 32}, "Give up", [this, i] { command({Verb::Research, i, 1}); }, false,
             "What has not been used up yet returns to the stores.");
      continue;
    }
    const auto need = !workshop ? format("Needs: {}", objectName(entry.site)) : !chartered ? std::string("Needs: Town charter") : price(entry.cost);
    g.text(row.x + 10, row.y + 49, need, !ready ? dim : mine.canPay(entry.cost) ? green : red, Font::Tiny);
    button({row.x + 264, row.y + 14, 84, 32}, "Research", [this, i] { command({Verb::Research, i}); }, false,
           format("{}   /   {} s", price(entry.cost), entry.seconds), ready && mine.canPay(entry.cost));
  }
  g.text(42, 742, "The town pays and its workshops do the rest.", muted, Font::Tiny);
}
}  // namespace battle::rts
