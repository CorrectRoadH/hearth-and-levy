#include "council.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
std::string_view commodity(Resource item) {
  switch (item) {
  case Resource::Food:
    return "food";
  case Resource::Wood:
    return "wood";
  case Resource::Stone:
    return "stone";
  case Resource::Ore:
    return "ore";
  default:
    return "supplies";
  }
}
std::string townName(const World &world, int slot) {
  const auto &side = world.config.slots[slot];
  return side.name.empty() ? std::string(name(side.faction)) : side.name;
}
std::string handoverText(const Treaty &t) {
  const auto status = t.handover == Handover::Reserved ? "reserved for envoys"
                      : t.handover == Handover::Collected ? "collected"
                                                          : "returned to stores";
  return format("{} {} {}", t.quantity, commodity(t.good), status);
}
std::string result(const WarCouncil &war) {
  switch (war.outcome) {
  case WarOutcome::Relieved:
    return "The shortage eased.";
  case WarOutcome::Recalled:
    return "You recalled the expedition.";
  case WarOutcome::Alarm:
    return "The watch turned back to defend the town.";
  case WarOutcome::Losses:
    return "Too few soldiers remained to carry on.";
  case WarOutcome::Empty:
    return "The watch found no supplies to take.";
  case WarOutcome::Timeout:
    return "The expedition ran out of time.";
  case WarOutcome::Outnumbered:
    return "Outnumbered, the watch withdrew.";
  case WarOutcome::Treaty:
    if (war.stage == WarStage::Return)
      return format("Terms met. {} {} on the road.", war.carried, commodity(war.reason));
    return format("Envoys delivered {} {}.", war.delivered, commodity(war.reason));
  case WarOutcome::Captured:
    if (war.stage == WarStage::Return)
      return format("{} {} on the road, {} delivered", war.carried, commodity(war.reason), war.delivered);
    return format("{} {} reached town stores.", war.delivered, commodity(war.reason));
  default:
    return "The expedition has ended.";
  }
}
// Keep names and goods in the private notice. A declaration gives the
// defender no information about the enemy's route, strength or position.
std::string declarations(const World &world, const WarCouncil &war) {
  std::string text;
  for (int i = 0; i < players; ++i) {
    const auto &raid = war.incoming[i];
    if (!raid.tick)
      continue;
    if (!text.empty())
      text += "     /     ";
    text += raid.storm() ? format("{} comes for our town. No terms.", townName(world, i))
                         : format("{} seeks {} {}", townName(world, i), raid.quantity, commodity(raid.good));
  }
  return text;
}
std::string advice(const WarCouncil &war) {
  if (war.threatened())
    return "The watch is preparing to defend the town.";
  if (war.stage == WarStage::Petition && war.policy == WarPolicy::Consult && !war.approved &&
      war.block != WarBlock::HomeThreat) {
    if (war.rival >= 0 && war.ready - war.reserve < war.minimum)
      return format("If approved, the watch waits until {} can leave.", war.minimum);
    return war.rival < 0 ? "Scouting leaves the decision to attack with you."
                         : "Approve a campaign or trade for supplies.";
  }
  switch (war.block) {
  case WarBlock::DefenceOnly:
    return "Defensive orders keep the watch at home.";
  case WarBlock::HomeThreat:
    return "The watch must defend the town first.";
  case WarBlock::Troops:
    if (war.rival < 0)
      return "A scout needs another soldier to guard home.";
    return format("Train at least {} to march, including a guard.", war.minimum);
  case WarBlock::Funds:
    return "The town cannot afford to send the watch.";
  case WarBlock::Trade:
    return "The watch is waiting for trade to bring relief.";
  case WarBlock::NoTarget:
    return "Scout a rival town, mine or market first.";
  default:
    break;
  }
  if (war.stage == WarStage::Scout)
    return war.rival >= 0 && war.policy == WarPolicy::Consult
               ? "Decide whether to attack once the scout returns."
               : "Only a store seen by our town can be targeted.";
  if (war.stage == WarStage::Muster)
    return "The watch is gathering before the march.";
  if (war.stage == WarStage::March)
    return "Supplies must be carried back to town.";
  if (war.stage == WarStage::Collect)
    return "Envoys have safe passage to collect the goods.";
  if (war.stage == WarStage::Return)
    return "Returning soldiers rejoin the watch at home.";
  if (war.stage == WarStage::Recover)
    return "The watch must rest before another campaign.";
  if (war.approved)
    return war.rival < 0 ? "You approved a scouting trip." : "You approved one expedition.";
  return "Only fit, paid soldiers can join an expedition.";
}
} // namespace

bool Council::needsWarConsent() const {
  const auto &war = town().war;
  return war.stage == WarStage::Petition && war.policy == WarPolicy::Consult && !war.approved &&
         !war.threatened() && !town().watch.alert(world().tick) && war.block != WarBlock::HomeThreat;
}

std::string Council::warNotice() const {
  const auto &w = world();
  const auto &war = town().war;
  std::string text;
  if (war.threatened()) {
    int count = 0, timeLeft = 0, storm = -1;
    for (int i = 0; i < players; ++i)
      if (const auto &notice = war.incoming[i]; notice.tick) {
        const int seconds = notice.storm() ? 0 : notice.secondsLeft(w.tick);
        if (seconds && (!timeLeft || seconds < timeLeft))
          timeLeft = seconds;
        if (notice.storm())
          storm = i;
        if (!count++)
          text = format("{} declared war over {}", townName(w, i), commodity(notice.good));
      }
    if (storm >= 0) {
      text = format("{} marches on our town centre", townName(w, storm));
      timeLeft = 0;
    } else if (count > 1)
      text = format("{} towns have declared war", count);
    if (timeLeft)
      text += format("   /   Terms open for {} s", timeLeft);
    else if (town().watch.hostiles)
      return {};
  } else if (town().watch.alert(w.tick))
    return {};
  else if (needsWarConsent())
    text = war.rival < 0 ? format("Families call for war over {}", commodity(war.reason))
                         : format("The watch seeks approval to attack {}", townName(w, war.rival));
  else if (w.tick - war.since < 10 * tickRate) {
    if (war.declared())
      text = format("At war with {} over {}", townName(w, war.rival), commodity(war.reason));
    else if (war.stage == WarStage::Collect)
      text =
          format("{} agreed to supply {} {}", townName(w, war.rival), war.pledged, commodity(war.reason));
    else if (war.stage == WarStage::Recover)
      text = result(war);
  }
  return text.empty() ? text : text + "   /   Shift + [G]";
}

void Council::warBanner() {
  const auto &w = world();
  const auto &c = town().war;
  const auto supply = commodity(c.reason);
  const auto targetName = c.rival >= 0 && c.site == Kind::Town
                              ? std::string(name(c.site, w.config.slots[c.rival].faction))
                              : objectName(c.site);
  auto location = [&](std::string_view suffix) {
    const auto siteLabel = format("   /   {}{}", targetName, suffix);
    return fit(townName(w, c.rival), 291 - g.length(siteLabel, Font::Tiny), Font::Tiny) + siteLabel;
  };
  const bool threat = c.threatened();
  const bool fighting = threat || c.declared();
  Mark emblem = fighting ? Mark::Swords : Mark::Shield;
  // New demands, live petitions and expeditions take priority. Keep a
  // receipt in the idle banner even after collection and the news fade.
  int latest = -1, count = 0;
  std::string terms;
  if (!threat && (c.stage == WarStage::Peace || c.stage == WarStage::Shortage)) {
    for (int i = 0; i < players; ++i) {
      const auto &t = c.treaties[i];
      if (!t.secondsLeft(w.tick))
        continue;
      if (latest < 0 || t.until > c.treaties[latest].until)
        latest = i;
      if (count++)
        terms += "   /   ";
      terms += format("{}   {}   {} s left", townName(w, i), handoverText(t), t.secondsLeft(w.tick));
    }
  }
  std::string title, detail;
  if (threat) {
    title = "War declared against us";
    detail = declarations(w, c);
  } else if (latest >= 0) {
    const auto &t = c.treaties[latest];
    emblem = Mark::Laurel;
    title = format("Raid truce with {}", townName(w, latest));
    if (count > 1) {
      const auto extra = format("    +{}", count - 1);
      title = fit(title, 291 - g.length(extra, Font::Bold)) + extra;
    }
    detail = format("{}   /   {} s left", handoverText(t), t.secondsLeft(w.tick));
  } else {
    switch (c.stage) {
    case WarStage::Shortage:
      title = format("{} shortage", name(c.reason));
      detail = c.reason==Resource::Food&&town().hungryHomes()?
        several(town().hungryHomes(),"home has","homes have")+" missed two meals.":
        "Families are weighing the cost of war.";
      break;
    case WarStage::Petition:
      emblem = Mark::Flag;
      title = format("Petition for war over {}", supply);
      detail = c.rival < 0 ? "A scout must find a rival store first." : location("");
      break;
    case WarStage::Scout:
      emblem = Mark::Eye;
      if (c.rival >= 0) {
        title = "Scout returning";
        detail = location(" sighted");
      } else {
        title = format("Searching for {}", supply);
        detail = "A scout is looking for a rival store.";
      }
      break;
    case WarStage::Muster:
    case WarStage::March:
      title = format("At war with {}", townName(w, c.rival));
      detail = format("{}   /   {} for {}", targetName,
                      c.stage == WarStage::Muster ? "Mustering" : "Marching", supply);
      break;
    case WarStage::Collect:
      emblem = Mark::Laurel;
      title = "Terms agreed";
      detail = format("{} {} reserved at {}", c.pledged, supply, townName(w, c.rival));
      break;
    case WarStage::Return:
    case WarStage::Recover:
      if (c.outcome == WarOutcome::Treaty)
        emblem = Mark::Laurel;
      title = c.stage == WarStage::Return ? "Returning home" : "The watch regroups";
      detail = result(c);
      break;
    default:
      title = "No petition for war";
      detail = "A majority of families can call for action.";
      break;
    }
  }
  Box box{42, 178, 349, 52};
  g.rect(box, fighting ? 0x56342b : blue, .86f);
  g.fade(box, fighting ? 0x923c22 : light, .44f);
  g.mark(emblem, {65, 204}, 30, fighting ? red : gold);
  g.text(89, 194, fit(title, 291), fighting ? red : cream, Font::Bold);
  g.text(89, 215, fit(detail, 291, Font::Tiny), muted, Font::Tiny);
  if (threat)
    hit(
        box,
        [this] {
          roster = false;
          setPage(Page::Watch);
          follow = false;
          centre(side().capital);
        },
        detail + "     /     Defend the town");
  else if (latest >= 0)
    hit(box, {}, terms + "   /   Manual orders still apply.");
  else if (c.rival >= 0 && c.stage != WarStage::Recover)
    hit(
        box,
        [this, p = c.objective] {
          follow = false;
          centre(p);
        },
        format("{}   /   Locate the last known site", title));
}

int Council::warIssue() const {
  const auto &c = town().war;
  // A local supply gap can be visible before a household wants to fight.
  // Keep the live petition selected when a different good runs short.
  int issue = warIndex(c.reason);
  if (issue < 0 || !c.demand[issue].shortage())
    for (int i = 0; i < int(warGoods.size()); ++i)
      if (c.demand[i].shortage() && (issue < 0 || c.demand[i].shortage() > c.demand[issue].shortage()))
        issue = i;
  return issue;
}

void Council::war(const WatchReport &watchReport) {
  const auto &t = town();
  const auto &c = t.war;
  const int issue = warIssue();
  g.label(42, 298, "TOWN STORES");
  const auto hungry=t.hungryHomes();
  g.text(391, 298, hungry?format("{} of {} homes going hungry",hungry,t.families.size()):"Select a good to trade",
         hungry?red:muted,Font::Tiny,Aln::Right);
  if(hungry)hit({187,284,204,24},[this]{openFamily(0);},
     "These households have missed at least two meals and have no food in the pantry.");
  for (int i = 0; i < int(warGoods.size()); ++i) {
    const auto item = warGoods[i];
    const auto &d = c.demand[i];
    const int gap = d.shortage();
    const bool chosen = i == issue && (gap || c.active());
    const auto held = t.balance(side(), item);
    Box tile{42 + 179.f * (i % 2), 314 + 55.f * (i / 2), 170, 49};
    g.rect(tile, tile.has(mouse) ? light : chosen ? blue : 0x1a2b30, .94f);
    if (chosen || tile.has(mouse))
      g.border(tile, gold, .8f);
    g.portrait(int(item), {tile.x + 24, tile.y + 24}, 41);
    g.text(tile.x + 50, tile.y + 15, name(item), chosen ? gold : cream, Font::Bold);
    const auto balance = gap                        ? format("{} short", gap)
                         : d.available < d.required ? format("{} due", d.arriving)
                                                    : format("{} in stores", held);
    g.text(tile.x + 50, tile.y + 34, fit(balance, 114, Font::Tiny),
           gap                        ? red
           : d.available < d.required ? gold
           : d.required               ? green
                                      : muted,
           Font::Tiny);
    if (d.pressure)
      g.text(tile.x + 160, tile.y + 16, format("{}%", d.pressure), gold, Font::Tiny, Aln::Right);
    hit(
        tile,
        [this, item] {
          good = item;
          setPage(Page::Market);
        },
        format("{} needed, {} held, {} due. Household pressure {}%. Open market.", d.required, held,
               d.arriving, d.pressure));
  }
  if (!raidTerms())
    householdVotes(issue);
  warOrders(issue, watchReport);
}

// Only an open demand can displace the household vote. The two steps use
// separate buttons so a double-click cannot release anything from stores.
bool Council::raidTerms() {
  std::array<int, players> candidates{};
  int count = 0, pos = 0;
  const auto &incoming = town().war.incoming;
  for (int i = 0; i < players; ++i) {
    const auto &raid = incoming[i];
    if (!raid.secondsLeft(world().tick) || raid.quantity <= 0 || raid.quantity > WarCouncil::termsLimit ||
        warIndex(raid.good) < 0)
      continue;
    if (i == offer.attacker)
      pos = count;
    candidates[count++] = i;
  }
  if (!count || world().finished() || side().defeated >= 0) {
    offer = {};
    return false;
  }
  const int attacker = candidates[pos];
  const auto notice = incoming[attacker];
  if (offer.attacker != attacker || offer.notice != notice)
    offer = {attacker, notice, false};
  const int stock = town().balance(side(), notice.good);
  const bool enough = stock >= notice.quantity;
  if (!enough)
    offer.confirming = false;

  const auto rival = townName(world(), attacker);
  const auto demand = format("{} {}", notice.quantity, commodity(notice.good));
  const int seconds = notice.secondsLeft(world().tick);
  const auto headingText = format("{} {}", offer.confirming ? "Reserve for" : "Terms with", rival);
  g.text(42, 439, fit(headingText, count > 1 ? 177.f : 268.f), cream, Font::Bold);
  hit({42, 424, count > 1 ? 177.f : 268.f, 28}, {},
      format("{} asks for {} from town stores", rival, demand));
  if (count > 1)
    button(
        {224, 425, 84, 27}, format("{} / {}   >", pos + 1, count),
        [this, next = candidates[(pos + 1) % count]] { offer = {next, {}, false}; }, false,
        "Review the next demand");
  g.text(391, 439, format("{} s left", seconds), seconds <= 5 ? red : gold, Font::Tiny, Aln::Right);

  // A new host snapshot may have arrived since this hit box was drawn.
  const auto current = [this, attacker, notice] {
    return playing() && hud && page == Page::War && !viewControl.active() && !world().finished() &&
           side().defeated < 0 && offer.attacker == attacker && offer.notice == notice &&
           town().war.incoming[attacker] == notice && notice.secondsLeft(world().tick) > 0 &&
           town().balance(side(), notice.good) >= notice.quantity;
  };
  const Box left{42, 457, 170, 39};
  if (offer.confirming) {
    button(left, "Cancel", [this] { offer.confirming = false; }, false, "Keep these goods in stores   Esc");
    button(
        {221, 457, 170, 39}, format("Confirm {}", demand),
        [this, attacker, notice, current] {
          if (!offer.confirming || !current())
            return;
          offer.confirming = false;
          Command order{Verb::War, int(WarOrder::Settle), attacker};
          order.serial = notice.tick;
          command(order);
        },
        true, format("Reserve {} from town stores for {}. Their envoys will collect.", demand, rival));
  } else {
    button(
        left, format("Offer {}", demand),
        [this, current] {
          if (current())
            offer.confirming = true;
        },
        false,
        enough ? format("Review terms with {} before reserving goods", rival)
               : "Only goods in town stores can be offered",
        enough);
    g.text(222, 466, format("{} in town stores", stock), cream, Font::Tiny);
    g.text(222, 485,
           enough ? format("{} would remain", stock - notice.quantity)
                  : format("{} more needed", notice.quantity - stock),
           enough ? muted : red, Font::Tiny);
  }
  return true;
}

void Council::householdVotes(int issue) {
  const auto &t = town();
  const auto *cause = issue < 0 ? nullptr : &t.war.demand[issue];
  const int families = int(t.families.size());
  const bool vote = cause && cause->shortage();
  const int support = vote ? cause->support : 0;
  const int majority = families / 2 + 1;
  if (!vote && families > 10) {
    const Box homes{42, 429, 349, 65};
    if (homes.has(mouse))
      g.rect(homes, blue, .8f);
    g.mark(Mark::House, {59, 460}, 29, gold);
    g.text(84, 447, format("{} households", families), cream, Font::Bold);
    g.text(388, 447, "View homes", gold, Font::Tiny, Aln::Right);
    g.text(84, 473, format("{} must back a petition for war.", majority), muted, Font::Tiny);
    hit(homes, [this] { openFamily(0); }, "See what each household needs");
    return;
  }
  g.text(42, 437,
         vote ? format("{} of {} back war over {}", support, families, commodity(warGoods[issue]))
              : "Household votes",
         vote && cause->majority(families) ? gold : cream, Font::Bold);
  hit({42, 424, 349, 75}, [this] { openFamily(0); }, "Inspect household supplies and support for war");
  // Give each early household its own vote and direct link. Switch to a
  // proportion once the settlement outgrows individually legible houses.
  if (families > 0 && families <= 10) {
    for (int i = 0; i < families; ++i) {
      const auto &f = t.families[i];
      const int pressure = vote ? f.grievance[issue] : 0;
      Box home{41 + i * 24.f, 449, 24, 24};
      if (home.has(mouse))
        g.rect(home, light);
      g.mark(Mark::House, home.centre(), 19, pressure >= warSupport ? gold : pressure ? brass : dim);
      hit(
          home, [this, id = f.id] { openFamily(id); },
          vote ? format("Family {}   /   {}% pressure   /   {}", f.id, pressure,
                        pressure >= warSupport ? "Supports war" : "No vote for war")
               : format("Inspect family {}", f.id));
    }
  } else if (families) {
    const float unit = 224.f / families;
    g.rect({42, 458, 224, 7}, blue);
    g.rect({42, 458, unit * std::min(support, families), 7}, gold);
    g.rect({42 + unit * majority - 1, 455, 2, 13}, cream);
  }
  if (families) {
    const bool passed = vote && cause->majority(families);
    const auto tally = passed ? std::string("Vote passed") : format("{} to pass", majority);
    g.text(391, 461, tally, passed ? green : muted, Font::Tiny, Aln::Right);
  }
  g.text(42, 486,
         vote ? format("{} held    {} on the way    {} needed", cause->available, cause->arriving,
                       cause->required)
              : "Select a home to see what the family needs.",
         muted, Font::Tiny);
}

bool Council::envoysOut() const {
  const auto &c = town().war;
  return c.stage == WarStage::Collect || (c.stage == WarStage::Return && c.outcome == WarOutcome::Treaty);
}

void Council::warOrders(int issue, const WatchReport &watchReport) {
  const auto &t = town();
  const auto &c = t.war;
  const bool envoys = envoysOut();
  divider(504);
  g.label(42, 525, envoys ? "ENVOYS" : c.active() ? "EXPEDITION" : "TOWN WATCH");
  if (c.active() && c.away) {
    g.text(264, 525,
           envoys                       ? "Locate envoys"
           : c.stage == WarStage::Scout ? "Locate scout"
                                        : "Locate force",
           gold, Font::Tiny, Aln::Right);
    hit(
        {165, 508, 104, 32},
        [this] {
          if (auto party = expeditionCentre()) {
            follow = false;
            centre(*party);
          }
        },
        "Find our soldiers without changing their orders");
  }
  if (c.rival >= 0 && c.stage >= WarStage::Petition && c.stage <= WarStage::Collect) {
    g.text(390, 525, envoys ? "Locate store" : "Locate target", gold, Font::Tiny, Aln::Right);
    hit(
        {271, 508, 120, 32},
        [this, p = c.objective] {
          follow = false;
          centre(p);
        },
        "Last known position of the rival store");
  } else if (c.stage == WarStage::Recover && c.until > world().tick)
    g.text(391, 525, format("{} s to regroup", (c.until - world().tick + tickRate - 1) / tickRate), muted,
           Font::Tiny, Aln::Right);
  const int ready = std::max(0, c.ready - c.reserve);
  const int training = watchReport.guards.training + watchReport.archers.training;
  const std::string strength =
      envoys ? format("{} {}    /    {} ready at home", c.away, c.away == 1 ? "envoy" : "envoys", c.ready)
      : c.active() ? format("{} of {} out    /    {} ready at home", c.away, c.sent, c.ready)
      : c.threatened()
          ? format("{} serving    /    {} responding", watchReport.soldiers(), watchReport.responders)
      : c.ready                ? format("{} can march    /    {} on home duty", ready, c.reserve)
      : training               ? format("{} in training", training)
      : watchReport.soldiers() ? "No soldiers ready to march"
                               : "No soldiers on duty";
  g.mark(envoys ? Mark::Laurel : Mark::Helmet, {54, 550}, 24);
  g.text(77, 550, fit(strength, 314), cream, Font::Bold);
  hit(
      {42, 538, 349, 25},
      [this] {
        roster = true;
        setPage(Page::Watch);
      },
      "Inspect soldiers and their current duty");
  // A report describes what the town saw at the site. It never counts
  // hostile units from the local world, even on the host.
  const bool report = c.rival >= 0 && c.observed >= 0 && !c.threatened() && c.stage >= WarStage::Petition &&
                      c.stage <= WarStage::March;
  const auto hintColour = c.block == WarBlock::None ? muted : gold;
  std::string guidance = advice(c);
  if (!c.active() && !c.threatened()) {
    if (c.block == WarBlock::Funds) {
      const int funded = side().stock[0] + side().stock[3] / WarCouncil::marchPay;
      guidance = format("Supplies cover {} of {} soldiers.", std::min(funded, c.minimum), c.minimum);
    } else if (c.block == WarBlock::Troops && c.rival >= 0 && ready < c.minimum)
      guidance = format("Need {} more to march after guarding home.", c.minimum - ready);
    else if (c.block == WarBlock::None && c.stage == WarStage::Peace) {
      if (watchReport.overdue)
        guidance = format("{} unpaid. Settle wages before marching.", watchReport.overdue);
      else if (training && c.ready)
        guidance = format("{} in training at home.", training);
      else if (training)
        guidance = "Recruits must finish training before marching.";
      else if (!watchReport.soldiers())
        guidance = "Choose Staffing to recruit a standing watch.";
      else if (c.ready && !ready)
        guidance = "Recruit more soldiers before sending a scout.";
    }
  }
  if (offer.attacker >= 0)
    g.text(42, 576, "If collection fails, the goods return to stores.", muted, Font::Tiny);
  else if (report)
    g.text(42, 576,
           format("{} {} last seen    /    Minimum force {}", c.observed,
                  c.observed == 1 ? "defender" : "defenders", c.minimum),
           muted, Font::Tiny);
  else
    g.text(42, 576, fit(guidance, 349, Font::Tiny), hintColour, Font::Tiny);
  divider(596);
  g.label(42, 618, "WAR POLICY");
  g.text(391, 618, spelt("Shift + [G]"), muted, Font::Tiny, Aln::Right);
  static constexpr std::array policies{"Ask me", "Delegate", "Defend"};
  static constexpr std::array orders{WarOrder::Consult, WarOrder::Delegate, WarOrder::Defend};
  static constexpr std::array hints{"Approve scouting and attacks separately.",
                                    "Families may send the watch by majority vote.",
                                    "The watch defends the town. Expeditions return."};
  for (int i = 0; i < int(policies.size()); ++i)
    button(
        {42 + 118.f * i, 634, 113, 34}, policies[i],
        [this, i] {
          if (int(town().war.policy) != i)
            command({Verb::War, int(orders[i])});
        },
        int(c.policy) == i, hints[i]);
  if (report)
    g.text(42, 689, fit(guidance, 349, Font::Tiny), hintColour, Font::Tiny);
  else
    g.text(42, 689, hints[int(c.policy)], cream, Font::Tiny);

  const bool approve = needsWarConsent();
  const bool recall =
      c.declared() || c.stage == WarStage::Scout || (c.stage == WarStage::Petition && c.approved);
  const bool scout = approve && c.rival < 0;
  const bool defend =
      (c.threatened() || t.watch.alert(world().tick) || c.block == WarBlock::HomeThreat) && !recall;
  const Box action{42, 711, 170, 40};
  if (defend || (!approve && !recall)) {
    const bool selectWatch =
        !defend && c.stage == WarStage::Peace &&
        std::ranges::any_of(t.adults, [this](const Resident &r) { return canCommand(r.id); });
    button(
        action, selectWatch ? "Select watch" : "Watch orders",
        [this, selectWatch] {
          if (selectWatch)
            muster(Job::Auto);
          roster = selectWatch;
          setPage(Page::Watch);
        },
        true,
        selectWatch ? "Select guards and archers who can take orders"
                    : "Set guard strength and protect a priority building");
  } else {
    const auto rival = !recall && !scout ? townName(world(), c.rival) : std::string{};
    std::string caption = recall ? "Recall" : scout ? "Send scout" : "Attack " + rival;
    if (g.length(caption, Font::Bold) > action.w - 10)
      caption = "Approve war";
    button(
        action, caption,
        [this, recall, serial = c.serial] {
          Command order{Verb::War, int(recall ? WarOrder::Recall : WarOrder::Approve)};
          order.serial = serial;
          command(order);
        },
        true,
        recall  ? "End this expedition and bring the watch home."
        : scout ? "Send one soldier to look for supplies. You decide whether to declare war."
                : format("Authorise war against {} over {} when the force is ready.", rival,
                         commodity(c.reason)));
  }
  button(
      {221, 711, 170, 40}, "Supply & trade",
      [this, issue] {
        if (offer.attacker >= 0)
          good = offer.notice.good;
        else if (issue >= 0)
          good = warGoods[issue];
        setPage(Page::Market);
      },
      false, "Arrange a shipment to cover the shortage");
  int owed=0;
  for(const auto& r:t.adults)owed+=r.marchOwed;
  const bool unpaid=owed>0&&offer.attacker<0;
  g.text(216, 771,
         offer.attacker >= 0 ? "Only this raid ends. Other orders stay in force."
         : unpaid ? "The town owes its volunteers "+several(owed,"coin")+"."
         : defend            ? "Select the watch under Roster to command it."
         : scout ? "One scout goes. The rest of the watch stays home."
         : t.famine() ? "Hungry families may volunteer with their own arms."
                 : format("Each soldier costs one ration or {} coins to send.", WarCouncil::marchPay),
         unpaid?gold:muted, Font::Tiny, Aln::Middle);
  if(unpaid)hit({42,758,349,25},[this]{setPage(Page::Accounts);},
     "March pay comes from the next town income. Open the accounts.");
}
} // namespace battle::rts
