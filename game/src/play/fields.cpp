#include "council.hpp"
#include "item_art.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;

void Council::fields() {
  auto &w = world();
  auto &t = town();
  heading("Farms", Mark::Laurel, 700);
  std::vector<int> farms;
  for (int id : w.structures) {
    auto &b = w.objects[id];
    if (b.kind == Kind::Farm && b.owner == session.local && b.alive())
      farms.push_back(id);
  }
  if (farms.empty()) {
    g.text(42, 197, "No fields planted yet.", muted);
    button(
        {42, 227, 349, 38}, "Plan a farm",
        [this] {
          projectGroup = 0;
          setPage(Page::Projects);
          plan = Kind::Farm;
        },
        true);
    return;
  }
  int size = int(farms.size());
  auto it = std::ranges::find(farms, plot);
  int pos = it == farms.end() ? 0 : int(it - farms.begin());
  plot = farms[pos];
  auto choose = [this](int id) {
    if (world().valid(id)) {
      site = plot = id;
      follow = false;
      centre(world().objects[id].p);
    }
  };
  button(
      {42, 180, 33, 36}, "<", [choose, id = farms[(pos + size - 1) % size]] { choose(id); }, false,
      "Previous field", size > 1);
  button(
      {358, 180, 33, 36}, ">", [choose, id = farms[(pos + 1) % size]] { choose(id); }, false, "Next field",
      size > 1);
  button(
      {85, 180, 263, 36}, i18n::trf("Field {} of {}", pos + 1, size), [choose, id = plot] { choose(id); },
      false, "Locate this field");
  auto &farm = w.objects[plot];
  auto &field = farm.field;
  bool ripe = field.mature(w.tick);
  bool free = field.empty();
  auto crop = field.planted;
  g.portrait(free ? portraits::seed : int(crop), {84, 273}, 78);
  g.text(144, 256, free ? "Seedbed" : name(crop), cream, Font::Heading);
  std::string stage = !farm.complete() ? std::string(i18n::tr("Under construction"))
                      : field.sower    ? std::string(i18n::tr("Sowing"))
                      : free           ? std::string(i18n::tr("Waiting for a planter"))
                      : ripe ? i18n::trf("{} left to harvest", farm.amount)
                             : i18n::trf("{}s to harvest", (field.ready - w.tick + tickRate - 1) / tickRate);
  g.text(144, 287, stage, ripe ? green : gold);
  g.rect({42, 328, 348, 5}, blue);
  float progress = !farm.complete() ? farm.progress()
                   : ripe           ? float(farm.amount) / cropInfo(crop).yield
                                    : field.growth(w.tick);
  g.rect({42, 328, 348 * std::clamp(progress, 0.f, 1.f), 5}, ripe ? green : gold);
  g.label(42, 364, "NEXT PLANTING");
  button(
      {269, 346, 122, 36}, "Automatic",
      [this, id = plot] { command({Verb::CropPlan, int(Resource::Count), id}); },
      field.plan == Resource::Count, "Rotate crops with demand", farm.complete());
  for (int i = 0; i < 3; i++) {
    Resource seed = crops[i];
    auto info = cropInfo(seed);
    Box row{42, 394 + 63.f * i, 349, 59};
    bool chosen = field.plan == seed;
    g.rect(row, chosen ? light : blue, chosen || row.has(mouse) ? .82f : .42f);
    if (chosen)
      g.border(row, brass);
    float y = row.centre().z;
    g.portrait(int(seed), {74, y}, 52);
    g.text(109, y - 10, name(seed), chosen ? gold : cream, Font::Bold);
    g.text(109, y + 12, i18n::trf("{} seconds   /   {} yield", info.seconds, info.yield), muted, Font::Tiny);
    g.text(378, y - 10, i18n::trf("{} stored", t.granary[seed]), t.granary[seed] ? green : red, Font::Tiny,
           Aln::Right);
    g.text(378, y + 12, i18n::trf("{} meals", info.meals), cream, Font::Tiny, Aln::Right);
    if (farm.complete())
      hit(
          row, [this, id = plot, seed] { command({Verb::CropPlan, int(seed), id}); },
          i18n::trf("One seed per plot. Cook 4 {} and 1 wood into {} meals.", i18n::tr(name(seed)), info.meals));
  }
  divider(600);
  label(627, "Harvests in this field", std::to_string(field.harvests), green);
  label(657, "Meals cooked in town", std::to_string(t.mealsCooked), gold);
  g.text(42, 693, "Planters use one stored seed. A new plan", muted, Font::Tiny);
  g.text(42, 713, "takes effect after the current harvest.", muted, Font::Tiny);
  button({42, 739, 168, 38}, "Food market", [this] {
    good = Resource::Wheat;
    setPage(Page::Market);
  });
  button({222, 739, 169, 38}, "Work & pay", [this] {
    workGroup = 1;
    setPage(Page::Contracts);
  });
}
} // namespace battle::rts
