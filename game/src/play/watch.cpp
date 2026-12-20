#include "council.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;

namespace {
// A foundation, a queued plan and a finished yard have different actions.
// Read only the player's own buildings and the last confirmed contracts.
struct TrainingSite {
  int id = 0;
  std::optional<Point> plan;
  std::string status;
  std::string detail;
  Colour tint = muted;
  bool militia = false;
};

TrainingSite trainingSite(const World &w, const TownView &t, int player, Job job, WatchStrength posts) {
  TrainingSite site;
  const bool bow = job == Job::Archer;
  const Kind kind = bow ? Kind::Range : Kind::Barracks;
  const auto &side = w.sides[player];
  const auto place = std::string(i18n::tr(bow ? "Range" : "Barracks"));
  const auto placeLower = std::string(i18n::tr(bow ? "range" : "barracks"));
  const auto &cost = spec(kind).cost;
  const bool drilling = !bow && std::ranges::any_of(t.adults, [&](const Resident &r) {
    return r.agreement.training() && r.workplace == side.base;
  });
  site.militia = drilling || (!bow && t.emergencyDrill(w, player));
  if (site.militia)
    site.id = side.base;
  else
    for (int id : w.structures) {
      const auto &b = w.objects[id];
      if (b.owner == player && b.kind == kind && b.alive() &&
          (!site.id || b.built > w.objects[site.id].built)) {
        site.id = id;
        if (b.complete())
          break;
      }
    }
  if (!site.id) {
    auto queued = std::ranges::find(t.plans, kind, &Proposal::kind);
    if (queued != t.plans.end()) {
      site.plan = queued->site;
      site.status = i18n::trf("{} queued", place);
      site.detail = std::string(i18n::tr("Waiting for a builder to start the plan."));
    } else {
      site.status = place;
      site.detail = posts.serving || posts.training
                        ? i18n::trf("Plan the {} under Defence.", placeLower)
                        : i18n::trf("Select {} to place the {}.", i18n::tr(bow ? "Archers" : "Guards"),
                                 placeLower);
    }
    const int wood = std::max(0, cost[1] - side.stock[1]);
    const int stone = std::max(0, cost[2] - side.stock[2]);
    if (site.plan && queued != t.plans.begin())
      site.detail = std::string(i18n::tr("Earlier projects come first."));
    else if (wood || stone) {
      const auto bill = wood && stone ? i18n::trf("{} wood and {} stone", wood, stone)
                        : wood        ? i18n::trf("{} wood", wood)
                                      : i18n::trf("{} stone", stone);
      site.detail = i18n::trf("{} still needs {}.", place, bill);
    }
    site.tint = posts.vacancies() ? gold : muted;
    return site;
  }
  const auto &yard = w.objects[site.id];
  if (!yard.complete()) {
    site.status = i18n::trf("{}   {}% built", place, int(100 * yard.progress()));
    const int crew = int(std::ranges::count_if(t.adults, [&](const Resident &r) {
      return r.job == Job::Build && r.workplace == site.id && r.agreement.active();
    }));
    site.detail = crew ? i18n::trf("{} {} assigned to the {}.", crew, i18n::tr(crew == 1 ? "builder" : "builders"),
                                placeLower)
                       : std::string(i18n::tr("Materials paid. Waiting for a builder."));
    site.tint = gold;
    return site;
  }
  if (drilling || (!site.militia && !posts.vacancies())) {
    site.status = drilling         ? std::string(i18n::tr("Town centre drill"))
                  : posts.training ? i18n::trf("{} in training", posts.training)
                  : posts.serving  ? std::string(i18n::tr("Fully staffed"))
                                   : i18n::trf("{} ready", place);
    site.tint = green;
    return site;
  }
  bool eligible = false, willing = false, available = false, equipped = false, funded = false;
  const int hour = Community::hour(w.tick);
  const bool night = (hour >= 21 || hour < 6) && !site.militia;
  bool resting = false;
  for (const auto &r : t.adults) {
    const auto &u = w.objects[r.id];
    if (u.kind != Kind::Worker || !u.alive() || r.agreement.training() || !jobAllowed(job, w.personSeed(r.id)))
      continue;
    eligible = true;
    if (r.id == t.market.office.resident || (r.choice != Job::Auto && r.choice != job))
      continue;
    willing = true;
    if (!canTrain(t,r,job))
      continue;
    equipped = true;
    if (!t.shiftPay(r, job, side.stock[3], side.stock[0]).funded())
      continue;
    funded = true;
    if (r.agreement.active() || r.visit.active() || u.controlled() || u.load || r.manualUntil > w.tick ||
        r.freeUntil > w.tick || r.post.duty == Duty::Shelter)
      continue;
    if (night && u.inside && u.inside == t.families[r.family].house)
      resting = true;
    else
      available = true;
  }
  site.tint = gold;
  if (!eligible)
    site.status = "No eligible workers";
  else if (!willing)
    site.status = "Other jobs assigned";
  else if (!equipped) {
    site.status = std::string(i18n::tr(bow?"Waiting for a bow":"Waiting for a sidearm"));
    site.detail = std::string(i18n::tr(bow?"Make a bow with six timber or buy one.":"Buy or forge a sword or a war spear."));
    if(bow&&side.stock[1]<bowTimber)site.status=i18n::trf("Need {} more wood",bowTimber-side.stock[1]);
  } else if (!funded) {
    site.status = std::string(i18n::tr("Training pay needed"));
    site.detail = i18n::trf(t.charter == Charter::Wages ? "One shift costs {} coins." : "One shift costs {} coins or one meal.",
                         2 + t.bonus[int(job)]);
  } else if (posts.training) {
    site.status = i18n::trf("{} training    {} open", posts.training, posts.vacancies());
    site.tint = green;
  } else if (!available && resting)
    site.status = "Workers are resting";
  else if (!available)
    site.status = "Waiting for a free worker";
  else if (site.militia)
    site.status = "Town centre drill available";
  else
    site.status = "Waiting for volunteers";
  return site;
}
} // namespace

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
  session.message(i18n::trf("{} deployed    /    Ctrl + right click to advance    /    Home for town", selected.size()));
  return centre * (1.f / float(selected.size()));
}

bool Council::formationVisible() const {
  if (!hud || world().finished() || side().defeated >= 0)
    return false;
  if (page == Page::Watch && roster)
    return true;
  if (page == Page::Orders)return selected.size()>1;
  if (page != Page::Residents && page != Page::None)
    return false;
  return std::ranges::any_of(selected, [this](int id) { return ownSoldier(id); });
}

Box Council::groupBox() const {
  return {g.width - 247, g.height - 361, 227, 77};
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
  const bool canSave = std::ranges::any_of(selected, [this](int id) { return canDirect(id); });
  for (int i = 0; i < int(controlGroups.size()); ++i) {
    const auto count = controlGroups[i].size();
    const bool chosen = activeGroup == i;
    const Box b{box.x + 12 + 52.f * i, box.y + 33, 47, 32};
    button(
        b, "",
        [this, i] {
          if (keys[KeyControl] || controlGroups[i].empty())
            saveGroup(i);
          else
            recallGroup(i);
        },
        chosen,
        count ? i18n::trf("Alt + {} selects. Select again to centre. Ctrl + {} replaces. Right click clears.",
                       i + 1, i + 1)
              : i18n::trf("Select soldiers, then click or press Ctrl + {} to save.", i + 1),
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
         selected.empty() ? std::string(i18n::tr("Town orders")) : i18n::trf("{} selected", selected.size()), muted, Font::Tiny,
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
        i18n::trf("F{}   /   {}   {}", i + 1, i18n::tr(choice.title), i18n::tr(choice.description)));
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
  const int trainees = report.guards.training + report.archers.training;
  const int enrolled = report.soldiers() + trainees;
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
               ? i18n::trf("{} {} in sight", orders.hostiles, i18n::tr(orders.hostiles == 1 ? "enemy" : "enemies"))
           : alert ? std::string(i18n::tr("Last sighting"))
                   : std::string(i18n::tr("No threats in sight")),
           alert ? red : cream, Font::Bold);
    std::string activity;
    auto add = [&](int count, std::string_view duty) {
      if (count)
        activity += format("{}{} {}", activity.empty() ? "" : "    ", count, i18n::tr(duty));
    };
    add(report.responders, "responding");
    add(report.sheltered, "sheltered");
    add(report.patrols, "on patrol");
    if (!alert) {
      add(trainees, "in training");
      add(report.field, "in the field");
    }
    if (activity.empty())
      activity =
          i18n::trf("{} eligible {} in town", report.eligible, i18n::tr(report.eligible == 1 ? "worker" : "workers"));
    g.text(89, 215, fit(activity, 292, Font::Tiny), muted, Font::Tiny);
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
      {42, 242, 112, 32}, "Staffing",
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
      {279, 242, 112, 32}, enrolled ? i18n::trf("Roster   {}", enrolled) : std::string(i18n::tr("Roster")),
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
    const int available =
        int(std::ranges::count_if(t.adults, [this](const Resident &r) { return canCommand(r.id); }));
    const auto guard = trainingSite(w, t, session.local, Job::Watch, report.guards);
    const auto archer = trainingSite(w, t, session.local, Job::Archer, report.archers);
    g.label(42, 300, "WATCH MINIMUM");
    g.text(391, 300, "Shift + click for 5", muted, Font::Tiny, Aln::Right);
    auto role = [&](float y, Job j, WatchStrength status, int minimum, const TrainingSite &place) {
      bool bows = j == Job::Archer;
      auto rule = bows ? WatchRule::Archers : WatchRule::Guards;
      const Box row{39, y - 19, 216, 47};
      if (row.has(mouse))
        g.rect(row, blue, .85f);
      g.mark(bows ? Mark::Aim : Mark::Helmet, {59, y + 3}, 29, gold);
      g.text(84, y - 6, bows ? "Archers" : "Guards", cream, Font::Bold);
      if (status.serving || status.target)
        g.text(249, y - 6, format("{} / {}", status.serving, status.target), cream, Font::Bold, Aln::Right);
      g.text(84, y + 14, fit(place.status, 169, Font::Tiny), place.tint, Font::Tiny);
      if (!place.id && !place.plan) {
        const auto &cost = spec(bows ? Kind::Range : Kind::Barracks).cost;
        g.portrait(int(Resource::Wood), {159, y + 14}, 22);
        g.text(174, y + 14, std::to_string(cost[1]), side().stock[1] < cost[1] ? red : cream, Font::Tiny);
        if (cost[2]) {
          g.portrait(int(Resource::Stone), {214, y + 14}, 21);
          g.text(228, y + 14, std::to_string(cost[2]), side().stock[2] < cost[2] ? red : cream, Font::Tiny);
        }
      }
      const int limit = w.config.limit - (bows ? orders.guards : orders.archers);
      auto change = [this, rule, minimum, limit](int direction) {
        const int increment = keys[KeyShift] ? 5 : 1;
        command({Verb::WatchPlan, int(rule), std::clamp(minimum + direction * increment, 0, limit)});
      };
      const auto hint =
          i18n::trf("Set a minimum of up to {} {}. Shift changes five at once. Zero restores Auto.", limit,
                 i18n::tr(bows ? "archers" : "guards"));
      button({261, y - 14, 30, 36}, "-", [change] { change(-1); }, false, hint, minimum > 0);
      g.text(326, y + 4, minimum ? std::to_string(minimum) : std::string(i18n::tr("Auto")), cream, Font::Bold, Aln::Middle);
      button({361, y - 14, 30, 36}, "+", [change] { change(1); }, false, hint, minimum < limit);
      if (status.serving || status.training) {
        hit(
            row,
            [this, j] {
              muster(j);
              roster = true;
            },
            i18n::trf("{} serving, {} training, {} open. Select available {}.", status.serving,
                   status.training, status.vacancies(), i18n::tr(bows ? "archers" : "guards")));
      } else if (place.id || place.plan) {
        hit(
            row,
            [this, id = place.id, queued = place.plan] {
              follow = false;
              if (world().valid(id)) {
                site = id;
                centre(world().objects[id].p);
              } else if (queued)
                centre(*queued);
            },
            place.detail.empty() ? std::string(i18n::tr("Locate the training site")) : i18n::trf("{} Click to locate.", place.detail));
      } else {
        const auto &cost = spec(bows ? Kind::Range : Kind::Barracks).cost;
        const auto price = cost[2] ? i18n::trf("{} wood, {} stone", cost[1], cost[2]) : i18n::trf("{} wood", cost[1]);
        hit(
            row, [this, bows] { startPlan(bows ? Kind::Range : Kind::Barracks, true); },
            i18n::trf("Plan {} for {}.", i18n::tr(bows ? "an archery range" : "a barracks"), price));
      }
    };
    role(339, Job::Watch, report.guards, orders.guards, guard);
    role(390, Job::Archer, report.archers, orders.archers, archer);
    g.portrait(int(Resource::Sword), {56, 429}, 25);
    g.text(76, 429, "Sword or spear", muted, Font::Tiny);
    g.portrait(int(Resource::Bow), {229, 429}, 25);
    g.text(250, 429, "One bow per archer", muted, Font::Tiny);
    divider(447);
    g.label(42, 470, "PATROL PRIORITY");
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
    if (focusIndex)
      button({280, 457, 111, 25}, "Reset", [protect] { protect(0); }, false, "Resume automatic patrols");
    stepper(
        {42, 487, 349, 35},
        focusIndex ? fit(format("{}   #{}", objectName(w.objects[orders.focus].kind), orders.focus), 275)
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
    g.text(42, 542, "Right click a finished building to protect it.", muted, Font::Tiny);
    divider(559);
    g.portrait(int(Resource::Sword), {65, 593}, 44);
    const int surplus=t.armoury[Resource::Sword]+t.armoury[Resource::WarSpear]+t.armoury[Resource::Bow];
    g.text(97,583,i18n::trf("{} weapons",surplus),cream,Font::Bold);
    g.text(97, 604,
           report.vacancies()
               ? i18n::trf("{} open {}", report.vacancies(), i18n::tr(report.vacancies() == 1 ? "post" : "posts"))
               : std::string(i18n::tr("Town stores")),
           muted, Font::Tiny);
    g.portrait(int(Resource::Gold), {245, 593}, 40);
    const int guardPay = 2 + t.bonus[int(Job::Watch)], bowPay = 2 + t.bonus[int(Job::Archer)];
    const auto wage = report.soldiers()    ? i18n::trf("{} coins", report.payroll)
                      : guardPay == bowPay ? i18n::trf("{} coins each", guardPay)
                                           : i18n::trf("{} to {} coins", std::min(guardPay, bowPay),
                                                    std::max(guardPay, bowPay));
    g.text(271, 583, fit(wage, 120), report.overdue ? red : gold, Font::Bold);
    g.text(271, 604,
           report.overdue      ? i18n::trf("{} unpaid", report.overdue)
           : report.soldiers() ? std::string(i18n::tr("Payroll per 30 s"))
                               : std::string(i18n::tr("Pay per 30 s")),
           muted, Font::Tiny);
    hit(
        {221, 565, 170, 54},
        [this] {
          workGroup = 0;
          setPage(Page::Contracts);
        },
        i18n::trf("Every 30 seconds each guard earns {} coins and each archer {}.", guardPay, bowPay));
    std::string note;
    if (report.overdue)
      note = "Watch pay is overdue. Check the treasury.";
    else if (report.guards.vacancies() && !guard.detail.empty())
      note = guard.detail;
    else if (report.archers.vacancies() && !archer.detail.empty())
      note = archer.detail;
    else if (t.leader.defenceOrder())
      note = "The town leader has called for more guards.";
    else if (report.vacancies())
      note = "Workers can volunteer between jobs.";
    else if (!enrolled)
      note = "Set a minimum to call for volunteers.";
    else
      note = i18n::trf("{} eligible for the watch", report.eligible);
    g.text(42, 636, fit(note, 349, Font::Body), report.overdue ? red : cream, Font::Body);
    button(
        {42, 661, 112, 35}, "Defence",
        [this] {
          projectGroup = 2;
          setPage(Page::Projects);
        },
        false, "Plan defences and training sites");
    button(
        {161, 661, 112, 35}, "Armoury",
        [this] {
          setPage(Page::Armoury);
        },
        false, "Lend, buy and order equipment");
    button(
        {280, 661, 111, 35}, "Watch pay",
        [this] {
          workGroup = 0;
          setPage(Page::Contracts);
        },
        false, "Offer extra pay for watch duty");
    if (enrolled) {
      button(
          {42, 712, 349, 40},
          available  ? i18n::trf("Select watch   {}", available)
          : trainees ? std::string(i18n::tr("Inspect training"))
                     : std::string(i18n::tr("Inspect roster")),
          [this, available] {
            if (available)
              muster(Job::Auto);
            roster = true;
          },
          true, available ? "Select guards and archers who can take orders" : "Check each resident's duty");
      g.text(217, 772,
             available ? "Ctrl + right click to advance and engage"
                       : "Orders resume when soldiers are available.",
             muted, Font::Tiny, Aln::Middle);
    } else {
      const bool firstGuard = !w.count(session.local, Kind::Barracks);
      g.rect({42, 710, 349, 69}, blue, .62f);
      g.mark(firstGuard ? Mark::Shield : Mark::Helmet, {66, 744}, 30, guard.militia ? gold : brass);
      g.text(91, 726,
             firstGuard ? (guard.militia ? "Emergency drill open" : "Emergency drill") : "Staff the watch",
             cream, Font::Bold);
      g.text(91, 747,
             firstGuard ? "During a raid, the town centre can train"
                        : "Trainees leave their regular jobs and",
             muted, Font::Tiny);
      g.text(91, 763, firstGuard ? "one guard with a weapon." : "join the patrol after their shift.", muted,
             Font::Tiny);
    }
    return;
  }
  std::vector<const Resident *> people;
  for (auto &r : t.adults)
    if (r.agreement.training() || military(w.objects[r.id].kind))
      people.push_back(&r);
  int pages = std::max(1, (int(people.size()) + 4) / 5);
  rosterPage = std::clamp(rosterPage, 0, pages - 1);
  if (people.empty()) {
    g.mark(Mark::Helmet, {216, 363}, 69, brass);
    g.text(217, 424, "No one is on duty yet", cream, Font::Button, Aln::Middle);
    g.text(217, 454, "Recruits appear here when training starts.", muted, Font::Body, Aln::Middle);
    button({80, 494, 273, 40}, "Set watch strength", [this] { roster = false; }, true,
           "Choose how many guards and archers to train");
    return;
  }
  for (int i = 0; i < 5 && rosterPage * 5 + i < int(people.size()); ++i) {
    const auto &r = *people[rosterPage * 5 + i];
    const auto &u = w.objects[r.id];
    bool training = r.agreement.training();
    float y = 317.f + i * 57;
    Box box{42, y - 26, 349, 51};
    auto shade = std::ranges::find(selected, r.id) != selected.end() ? light
                 : box.has(mouse)                                    ? blue
                                                                     : 0x1c3033;
    g.rect(box, shade, .87f);
    g.mark(r.job == Job::Archer ? Mark::Aim : Mark::Helmet, {64, y}, 26);
    g.text(88, y + 11, r.job == Job::Archer ? "Archer" : "Guard", muted, Font::Tiny);
    const bool envoy = r.post.duty == Duty::Expedition && envoysOut();
    const bool escort =
        t.errand.active() && t.errand.kind == ErrandKind::Escort && t.errand.resident == r.id;
    auto duty = std::string(i18n::tr(envoy          ? "Envoy"
                : escort       ? "Cart escort"
                : training     ? (u.inside ? "Training" : "En route")
                : u.swing >= 0 ? "Fighting"
                               : name(r.post.duty)));
    std::string where;
    if (training)
      where = format("{}    {}%", i18n::tr(r.workplace == side().base ? "Town centre drill" :
                                  r.job == Job::Archer ? "Range" : "Barracks"),
                     r.agreement.progress * 100 / std::max(1, r.agreement.quota));
    else if (r.post.spoils)
      where = i18n::trf("Carrying {} {}", r.post.spoils, i18n::tr(name(t.war.reason)));
    else if (envoy)
      where = std::string(i18n::tr("Safe passage"));
    else if (escort)
      where = std::string(i18n::tr("Guarding a shipment"));
    else if (r.unpaidSince)
      where = std::string(i18n::tr("Unpaid"));
    else if (w.valid(r.post.site))
      where = format("{} #{}", objectName(w.objects[r.post.site].kind), r.post.site);
    else
      where = i18n::trf("{} / {} health", u.hp, u.maxHp);
    g.text(88, y - 10, fit(residentName(r.id), 282 - g.length(duty, Font::Bold)), cream, Font::Bold);
    g.text(380, y - 10, duty, r.post.duty == Duty::Respond ? red : gold, Font::Bold, Aln::Right);
    g.text(380, y + 11, fit(where, 225, Font::Tiny), muted, Font::Tiny, Aln::Right);
    hit(
        box,
        [this, id = r.id] {
          pick(id);
          follow = true;
        },
        "Inspect and follow this resident");
  }
  button({42, 581, 54, 31}, "<", [this] { --rosterPage; }, false, {}, rosterPage > 0);
  g.text(216, 597, i18n::trf("Page {} of {}", rosterPage + 1, pages), muted, Font::Body, Aln::Middle);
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
            field(FieldOrder::Hold);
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
      ready ? i18n::trf("Return {} to town duty", selected.size()) : std::string(i18n::tr("Select soldiers to issue orders")),
      [this] { command({Verb::Stop, 0, 0, {}, selected}); }, false,
      "End field orders and resume automatic protection", ready);
}
} // namespace battle::rts
