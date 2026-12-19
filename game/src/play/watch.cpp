#include "council.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
// Bind only the watch members who actually reached this player's lane.
// A raid or an unpaid shift can thin the ranks even during deployment.
std::optional<Point> Council::fieldOpening(bool focusArmy) {
  if (!world().config.muster || world().finished())
    return {};
  Point centre{};
  for (const auto &r : town().adults) {
    if (r.post.duty != Duty::Field || !canCommand(r.id))
      continue;
    const auto &u = world().objects[r.id];
    controlGroups[0].push_back(r.id);
    controlGroups[u.kind == Kind::Bowman ? 2 : 1].push_back(r.id);
    centre = centre + u.p;
  }
  if (controlGroups[0].empty() || !focusArmy)
    return {};
  selected = controlGroups[0];
  activeGroup = 0;
  site = selected.front();
  setPage(Page::None);
  session.message(format("{} deployed    /    Ctrl + right click to advance    /    Home for town", selected.size()));
  return centre * (1.f / float(selected.size()));
}

bool Council::formationVisible() const {
  if (!hud || world().finished() || side().defeated >= 0)
    return false;
  if (page == Page::Watch && roster)
    return true;
  if (page != Page::Residents && page != Page::None)
    return false;
  return std::ranges::any_of(selected, [this](int id) { return ownSoldier(id); });
}

Box Council::groupBox() const {
  return {g.width - 247, g.height - 337, 227, 77};
}

void Council::groupButtons() {
  if (world().finished() || side().defeated >= 0 || page == Page::Menu || page == Page::Help ||
      plan != Kind::Count)
    return;
  if (!formationVisible() &&
      std::ranges::all_of(controlGroups, [](const auto &group) { return group.empty(); }))
    return;
  const auto box = groupBox();
  panel(box);
  g.label(box.x + 12, box.y + 18, "GROUPS");
  g.text(box.x + box.w - 12, box.y + 18, "Ctrl save   /   Alt select", muted, Font::Tiny, Aln::Right);
  const bool canSave = std::ranges::any_of(selected, [this](int id) { return canCommand(id); });
  for (int i = 0; i < int(controlGroups.size()); ++i) {
    const auto count = controlGroups[i].size();
    const bool chosen = activeGroup == i;
    const Box b{box.x + 12 + 52.f * i, box.y + 33, 47, 32};
    button(
        b, "",
        [this, i] {
          if (keys[VK_CONTROL] || controlGroups[i].empty())
            saveGroup(i);
          else
            recallGroup(i);
        },
        chosen,
        count ? format("Alt + {} selects. Select again to centre. Ctrl + {} replaces. Right click clears.",
                       i + 1, i + 1)
              : format("Select soldiers, then click or press Ctrl + {} to save.", i + 1),
        count || canSave,
        [this, i] {
          controlGroups[i].clear();
          if (activeGroup == i)
            activeGroup = -1;
        });
    g.text(b.x + 6, b.y + 16, std::to_string(i + 1),
           chosen             ? dark
           : count || canSave ? gold
                              : dim,
           Font::Bold);
    g.rect({b.x + 19, b.y + 7, 1, 18}, chosen ? dark : brass, .45f);
    g.text(b.x + 33, b.y + 16, count ? std::to_string(count) : "+",
           chosen  ? dark
           : count ? cream
                   : dim,
           Font::Tiny, Aln::Middle);
  }
}

Box Council::formationBox() const {
  const auto groups = groupBox();
  return {groups.x, groups.y - 162, groups.w, 149};
}

void Council::formations() {
  // This is the town's standing order for future group destinations.
  // Highlight only the formation confirmed by the host.
  const auto box = formationBox();
  panel(box);
  g.label(box.x + 12, box.y + 18, "FORMATION");
  g.text(box.x + box.w - 12, box.y + 18,
         selected.empty() ? "Town orders" : format("{} selected", selected.size()), muted, Font::Tiny,
         Aln::Right);
  struct Choice {
    const char *title;
    const char *description;
    int columns, rows;
    float gap;
  };
  static constexpr Choice choices[]{{"Line", "Spread the front across open ground.", 4, 2, 6.f},
                                    {"Column", "March up to three abreast on narrow roads.", 3, 4, 5.f},
                                    {"Square", "Keep the ranks in a compact block.", 3, 3, 5.f},
                                    {"Loose", "Leave more space between soldiers.", 3, 3, 8.5f}};
  for (int i = 0; i < int(std::size(choices)); ++i) {
    const auto &choice = choices[i];
    const bool chosen = side().formation == Formation(i);
    const Box b{box.x + 12 + 105.f * (i % 2), box.y + 33 + 44.f * (i / 2), 98, 39};
    button(
        b, "", [this, i] { command({Verb::Formation, i}); }, chosen,
        format("F{}   /   {}   {}", i + 1, choice.title, choice.description));
    const auto inkColour = chosen ? dark : gold;
    // Whole-pixel ranks stay legible even when the HUD is scaled down.
    const float size = std::max(1.f, std::round(3.25f * g.scale));
    const float spacing = std::max(size + 1, std::round(choice.gap * g.scale));
    const float left = std::round((b.x + 17) * g.scale - .5f * (spacing * (choice.columns - 1) + size));
    const float topRow = std::round((b.y + 19.5f) * g.scale - .5f * (spacing * (choice.rows - 1) + size));
    for (int row = 0; row < choice.rows; ++row)
      for (int col = 0; col < choice.columns; ++col)
        g.rect({(left + spacing * col) / g.scale, (topRow + spacing * row) / g.scale, size / g.scale,
                size / g.scale},
               inkColour);
    g.text(b.x + 34, b.y + 12, choice.title, chosen ? dark : cream, Font::Bold);
    g.text(b.x + 34, b.y + 28, format("F{}", i + 1), inkColour, Font::Tiny);
  }
  g.text(box.centre().x, box.y + 132, "Next move, advance or patrol", muted, Font::Tiny, Aln::Middle);
}

void Council::muster(Job filter) {
  activeGroup = -1;
  selected.clear();
  follow = false;
  for (const auto &r : town().adults) {
    if (!canCommand(r.id))
      continue;
    if (filter != Job::Auto && r.job != filter)
      continue;
    if (selected.size() < maxSelection)
      selected.push_back(r.id);
  }
  if (!selected.empty())
    site = selected.front();
}

void Council::watch() {
  const auto &t = town();
  const auto &w = world();
  const auto &orders = t.watch;
  const auto report = t.watchReport(w, session.local);
  const bool alert = orders.alert(w.tick);
  const bool council = page == Page::War;
  heading(council ? "War council" : "Town watch", council ? Mark::Swords : Mark::Shield, 703);
  if (council || (t.war.threatened() && !alert)) {
    warBanner();
  } else {
    Box banner{42, 178, 349, 52};
    g.rect(banner, alert ? 0x56342b : blue, .77f);
    g.fade(banner, alert ? 0x923c22 : light, .44f, false);
    g.mark(alert ? Mark::Swords : Mark::Shield, {65, 204}, 30, alert ? red : gold);
    g.text(89, 194,
           orders.hostiles
               ? format("{} {} in sight", orders.hostiles, orders.hostiles == 1 ? "enemy" : "enemies")
           : alert ? "Last sighting"
                   : "No threats in sight",
           alert ? red : cream, Font::Bold);
    g.text(89, 215,
           format("{} on patrol    {} responding    {} sheltered", report.patrols, report.responders,
                  report.sheltered),
           muted, Font::Tiny);
    if (alert)
      hit(
          banner,
          [this] {
            follow = false;
            centre(town().watch.lastSeen);
          },
          "Locate the last reported threat");
  }
  button(
      {42, 242, 112, 32}, "Orders",
      [this] {
        roster = false;
        setPage(Page::Watch);
      },
      !council && !roster, "Set staffing and patrol priorities   G");
  button(
      {160, 242, 113, 32}, "War council", [this] { setPage(Page::War); }, council,
      "Shortages, household petitions and campaigns   Shift + G");
  if (!council && (t.war.threatened() || t.war.stage == WarStage::Petition || t.war.declared()))
    g.mark(Mark::Diamond, {268, 246}, 12, t.war.threatened() ? red : gold);
  button(
      {279, 242, 112, 32},
      format("Roster   {}", report.soldiers() + report.guards.training + report.archers.training),
      [this] {
        roster = true;
        setPage(Page::Watch);
      },
      !council && roster);
  if (council) {
    war(report);
    return;
  }
  if (!roster) {
    g.label(42, 300, "MINIMUM STRENGTH");
    g.text(391, 300, format("{} eligible workers", report.eligible), muted, Font::Tiny, Aln::Right);
    auto role = [&](float y, Job j, WatchStrength status, int minimum) {
      bool bows = j == Job::Archer;
      auto rule = bows ? WatchRule::Archers : WatchRule::Guards;
      g.mark(bows ? Mark::Aim : Mark::Helmet, {59, y + 3}, 29, gold);
      g.text(84, y - 6, format("{}    {} / {}", bows ? "Archers" : "Guards", status.serving, status.target),
             cream, Font::Bold);
      g.text(84, y + 14, format("{} training    {} open", status.training, status.vacancies()), muted,
             Font::Tiny);
      const int limit = w.config.limit - (bows ? orders.guards : orders.archers);
      auto change = [this, rule, minimum, limit](int direction) {
        const int increment = keys[VK_SHIFT] ? 5 : 1;
        command({Verb::WatchPlan, int(rule), std::clamp(minimum + direction * increment, 0, limit)});
      };
      const auto hint =
          format("Change by one, or five with Shift. Up to {} {} with the current town limit.", limit,
                 bows ? "archers" : "guards");
      button({261, y - 14, 30, 36}, "-", [change] { change(-1); }, false, hint, minimum > 0);
      g.text(326, y + 4, minimum ? std::to_string(minimum) : "Auto", cream, Font::Bold, Aln::Middle);
      button({361, y - 14, 30, 36}, "+", [change] { change(1); }, false, hint, minimum < limit);
      hit(
          {42, y - 16, 215, 42},
          [this, j] {
            muster(j);
            roster = true;
          },
          bows ? "Select available archers. Each needs a kit and six wood."
               : "Select available guards. Each needs an armour kit.");
    };
    role(339, Job::Watch, report.guards, orders.guards);
    role(390, Job::Archer, report.archers, orders.archers);
    g.text(42, 429, "Shift + click", gold, Font::Tiny);
    g.text(128, 429, "Change by five. Zero restores Auto.", muted, Font::Tiny);
    divider(447);
    g.label(42, 470, "PROTECT FIRST");
    std::vector<int> sites{0};
    for (int id : w.structures) {
      const auto &b = w.objects[id];
      if (b.alive() && b.complete() && b.owner == session.local && sentrySite(b.kind))
        sites.push_back(id);
    }
    auto current = std::ranges::find(sites, orders.focus);
    int focusIndex = current == sites.end() ? 0 : int(current - sites.begin());
    int n = int(sites.size());
    int previous = sites[(focusIndex + n - 1) % n], next = sites[(focusIndex + 1) % n];
    auto protect = [this](int id) { command({Verb::WatchPlan, int(WatchRule::Protect), id}); };
    stepper(
        {42, 487, 349, 35},
        focusIndex ? format("{}   #{}", objectName(w.objects[orders.focus].kind), orders.focus)
                   : "Automatic patrols",
        [protect, previous] { protect(previous); }, [protect, next] { protect(next); });
    hit(
        {76, 487, 280, 35},
        [this, id = orders.focus] {
          if (world().valid(id)) {
            follow = false;
            site = id;
            centre(world().objects[id].p);
          }
        },
        focusIndex ? "Locate the protected site" : "Guards prefer exposed workplaces and spread out");
    g.text(42, 542, "Right click a completed building to prioritise it.", muted, Font::Tiny);
    divider(559);
    g.portrait(int(Resource::Kit), {65, 593}, 44);
    g.text(97, 583, format("{} spare kits", t.armour), cream, Font::Bold);
    g.text(97, 604, format("{} open posts", report.vacancies()), muted, Font::Tiny);
    g.portrait(int(Resource::Gold), {245, 593}, 40);
    g.text(271, 583, format("{} coins", report.payroll), report.overdue ? red : gold, Font::Bold);
    g.text(271, 604, report.overdue ? format("{} unpaid", report.overdue) : "each 30 s", muted, Font::Tiny);
    std::string note;
    if (report.overdue)
      note = "Watch pay is overdue. Check the treasury.";
    else if (report.guards.vacancies() && !w.count(session.local, Kind::Barracks))
      note = "Guards need a completed barracks.";
    else if (report.archers.vacancies() && !w.count(session.local, Kind::Range))
      note = "Archers need a completed range.";
    else if (report.vacancies() && !report.eligible)
      note = "Waiting for eligible adult residents.";
    else if (report.vacancies() > t.armour)
      note = "Forge or trade for more kits.";
    else if (report.archers.vacancies() && side().stock[1] < 6)
      note = "Each new bow needs six wood.";
    else if (t.leader.defenceOrder())
      note = "Defence calls up a third of the adults.";
    else if (report.vacancies())
      note = "Residents can volunteer between jobs.";
    else if (!report.soldiers())
      note = "Choose a minimum or wait for volunteers.";
    else
      note = "Taking a post leaves one fewer worker.";
    g.text(42, 636, note, cream);
    button(
        {42, 661, 112, 35}, "Defence",
        [this] {
          projectGroup = 2;
          setPage(Page::Projects);
        },
        false, "Plan defences and training sites");
    button(
        {161, 661, 112, 35}, "Armour",
        [this] {
          good = Resource::Kit;
          setPage(Page::Market);
        },
        false, "Set a reserve or buy armour kits");
    button(
        {280, 661, 111, 35}, "Watch pay",
        [this] {
          workGroup = 0;
          setPage(Page::Contracts);
        },
        false, "Offer extra pay for watch duty");
    button(
        {42, 712, 349, 40}, "Select watch",
        [this] {
          muster(Job::Auto);
          roster = true;
        },
        true, "Select guards and archers who are outside", report.soldiers() > 0);
    g.text(217, 772, "Ctrl + right click to advance and engage", muted, Font::Tiny, Aln::Middle);
    return;
  }
  std::vector<const Resident *> people;
  for (auto &r : t.adults)
    if (r.agreement.kit || military(w.objects[r.id].kind))
      people.push_back(&r);
  int pages = std::max(1, (int(people.size()) + 4) / 5);
  rosterPage = std::clamp(rosterPage, 0, pages - 1);
  if (people.empty()) {
    g.mark(Mark::Helmet, {216, 363}, 69, brass);
    g.text(217, 424, "No one is on duty yet.", cream, Font::Button, Aln::Middle);
    g.text(217, 454,
           world().config.map == Map::Frontier ? "Civilians train at the barracks or range."
                                               : "Build a barracks or an archery range.",
           muted, Font::Body, Aln::Middle);
    g.text(217, 479, "Volunteers train with real equipment.", muted, Font::Body, Aln::Middle);
  }
  for (int i = 0; i < 5 && rosterPage * 5 + i < int(people.size()); ++i) {
    const auto &r = *people[rosterPage * 5 + i];
    const auto &u = w.objects[r.id];
    bool training = r.agreement.kit;
    float y = 317.f + i * 57;
    Box box{42, y - 26, 349, 51};
    auto shade = std::ranges::find(selected, r.id) != selected.end() ? light
                 : box.has(mouse)                                    ? blue
                                                                     : 0x1c3033;
    g.rect(box, shade, .87f);
    g.mark(r.job == Job::Archer ? Mark::Aim : Mark::Helmet, {64, y}, 26);
    g.text(88, y - 10, residentName(r.id), cream, Font::Bold);
    g.text(88, y + 11, r.job == Job::Archer ? "Archer" : "Guard", muted, Font::Tiny);
    const bool envoy = r.post.duty == Duty::Expedition && envoysOut();
    const bool escort =
        t.errand.active() && t.errand.kind == ErrandKind::Escort && t.errand.resident == r.id;
    auto duty = envoy          ? "Envoy"
                : escort       ? "Cart escort"
                : training     ? (u.inside ? "Training" : "En route")
                : u.swing >= 0 ? "Fighting"
                               : std::string(name(r.post.duty));
    std::string where;
    if (training)
      where = format("{}% complete", r.agreement.progress * 100 / std::max(1, r.agreement.quota));
    else if (r.post.spoils)
      where = format("Carrying {} {}", r.post.spoils, name(t.war.reason));
    else if (envoy)
      where = "Safe passage";
    else if (escort)
      where = "Guarding a shipment";
    else if (r.unpaidSince)
      where = "Unpaid";
    else if (w.valid(r.post.site))
      where = format("{} #{}", objectName(w.objects[r.post.site].kind), r.post.site);
    else
      where = format("{} / {} health", u.hp, u.maxHp);
    g.text(380, y - 10, duty, r.post.duty == Duty::Respond ? red : gold, Font::Bold, Aln::Right);
    g.text(380, y + 11, where, muted, Font::Tiny, Aln::Right);
    hit(
        box,
        [this, id = r.id] {
          pick(id);
          follow = true;
        },
        "Inspect and follow this resident");
  }
  button({42, 581, 54, 31}, "<", [this] { --rosterPage; }, false, {}, rosterPage > 0);
  g.text(216, 597, format("Page {} of {}", rosterPage + 1, pages), muted, Font::Body, Aln::Middle);
  button({337, 581, 54, 31}, ">", [this] { ++rosterPage; }, false, {}, rosterPage + 1 < pages);
  divider(626);
  for (int i = 0; i < 3; ++i) {
    Job kind = std::array{Job::Auto, Job::Watch, Job::Archer}[i];
    button(
        {42 + 118.f * i, 640, 112, 33}, std::array{"Select all", "Guards", "Archers"}[i],
        [this, kind] { muster(kind); }, false, "Select active soldiers",
        i == 0   ? report.soldiers() > 0
        : i == 1 ? report.guards.serving > 0
                 : report.archers.serving > 0);
  }
  bool ready =
      !selected.empty() && std::ranges::all_of(selected, [this](int id) { return canCommand(id); });
  for (int i = 0; i < 3; ++i) {
    auto order = std::array{Verb::AttackMove, Verb::Patrol, Verb::Hold}[i];
    button(
        {42 + 118.f * i, 684, 112, 36}, std::array{"Advance", "Patrol", "Hold"}[i],
        [this, order] {
          if (order == Verb::Hold) {
            command({order, 0, 0, {}, selected});
            manoeuvre = Verb::Go;
          } else {
            setPage(Page::None);
            manoeuvre = order;
            follow = false;
          }
        },
        i == 0,
        i == 0   ? "Choose a destination and fight on the way"
        : i == 1 ? "Choose the far end of this patrol"
                 : "Defend the current position",
        ready);
  }
  button(
      {42, 733, 349, 37},
      ready ? format("Return {} to town duty", selected.size()) : "Select soldiers to issue orders",
      [this] { command({Verb::Stop, 0, 0, {}, selected}); }, false,
      "End field orders and resume automatic protection", ready);
}
} // namespace battle::rts
