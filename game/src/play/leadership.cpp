#include "council.hpp"
#include "ui/i18n.hpp"
#include <tuple>

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
constexpr std::array goals{"Auto", "Food", "Housing", "Defence", "Trade"};
constexpr std::array goalHints{"Let the leader choose a goal from the town's needs.",
                               "Deliver food to town stores or cook meals.",
                               "Supply timber and stone or finish building shifts.",
                               "Aim for one in three adults on watch. Forge arms or train recruits.",
                               "Complete trading trips and return with the cart."};
constexpr std::array reasons{"A priority chosen by the player.",    "The town needs food for its families.",
                             "The watch faces a military threat.",  "Some families still need homes.",
                             "Projects need building supplies.",    "The market needs trade or income.",
                             "The watch needs recruits or armour.", "The town needs a deeper reserve."};
constexpr std::array styles{"Persuade", "Reward", "Compel", "Entrust"};
constexpr std::array styleHints{"Trust and the leader's skills attract volunteers.",
                                "Fund bonuses for new automatic goal shifts.",
                                "Compulsion costs trust. A refusal risks a penalty.",
                                "Let the leader set pay and tax within your limits."};
constexpr std::array advice{"On course",       "Saving wages", "Food shortage", "Town at risk",
                            "Behind schedule", "Low trust",    "Goal met"};
constexpr std::array penalties{"Warning", "Fine", "Duty"};
constexpr std::array penaltyHints{"Issue a warning without taking any coins.",
                                  "Take up to two spare coins. Trust falls further.",
                                  "Require one extra shift. Trust falls further."};
} // namespace

void Council::leadership() {
  const auto &t = town();
  const auto &l = t.leader;
  const auto *leader = t.find(l.resident);
  const auto *candidate = person();
  if (!candidate) {
    g.text(216, 270, "No living adults remain.", muted, Font::Body, Aln::Middle);
    return;
  }
  const bool enabled = !world().finished() && side().defeated < 0;
  const bool appointed = leader && enabled;
  const bool chosen = candidate == leader;
  // A late click must address exactly the leader and policy shown when
  // the control was drawn. The host validates the same serial.
  auto order = [this, serial = l.serial](LeadershipOrder verb, int value) {
    return [this, serial, verb, value] {
      if (!playing() || town().leader.serial != serial || page != Page::Leader)
        return;
      Command c{Verb::Leadership, int(verb), value};
      c.serial = serial;
      command(c);
    };
  };
  residentPicker(*candidate, 221);
  auto &ranks = candidate->skills.rank;
  auto best = std::ranges::max_element(ranks);
  const auto skill = *best ? i18n::trf("Skilled in {} ({}).", i18n::tr(name(Skill(best - ranks.begin()))), *best)
                           : std::string(i18n::tr("Still learning a trade."));
  const auto candidateHint =
      i18n::trf("{} Leaders keep their job and persuade best in trades they know.", skill);
  if (chosen) {
    button(
        {42, 265, 170, 33}, "Locate leader",
        [this, id = l.resident] {
          if (world().valid(id)) {
            follow = false;
            centre(world().objects[id].p);
          }
        },
        false, candidateHint);
  } else {
    button({42, 265, 170, 33}, i18n::trf(leader ? "Choose {}" : "Appoint {}", residentName(candidate->id)),
           order(LeadershipOrder::Appoint, candidate->id), true, candidateHint, enabled);
  }
  if (leader) button({221, 265, 170, 33}, i18n::trf("Dismiss {}", residentName(l.resident)),
         order(LeadershipOrder::Appoint, 0), false,
         "Pause recruitment for the goal. The deadline and accrued taxes still stand.", appointed);

  const auto trustTint = l.trust < 40 ? red : l.trust >= 65 ? green : gold;
  g.label(42, 319, "TRUST");
  g.text(106, 319, format("{}%", l.trust), trustTint, Font::Bold);
  g.text(391, 319, i18n::trf("{} of {} families at 50% or more", l.supporters, t.families.size()), cream,
         Font::Tiny, Aln::Right);
  g.rect({42, 335, 349, 5}, blue);
  g.rect({42, 335, 349.f * l.trust / 100, 5}, trustTint);
  hit(
      {42, 305, 349, 38}, [this] { openFamily(0); },
      "Families support the leader at 50% trust. Review their needs.");

  if (!leader) {
    // Make appointment a decision about a person. Ordinances belong to
    // the incumbent, so no inactive wall of taxes and punishments here.
    button({221, 265, 170, 33}, "View resident", [this, id = candidate->id] { pick(id); },
           false, "Inspect their household, skills and current work.");
    const auto &family = t.families[candidate->family];
    const auto &u = world().objects[candidate->id];
    g.label(42, 370, "CANDIDATE");
    g.mark(Mark::Laurel, {70, 409}, 39, brass);
    g.text(104, 397, fit(skill, 285, Font::Bold), cream, Font::Bold);
    auto role = candidate->job == Job::Auto ? objectName(u.kind) : std::string(i18n::tr(name(candidate->job)));
    g.text(104, 422, fit(i18n::trf("{}     Household trust {}%", role, family.civic.trust), 285),
           muted, Font::Body);
    divider(454);
    g.label(42, 480, "AFTER APPOINTMENT");
    g.text(42, 511, "Your leader keeps their usual work.", cream);
    g.text(42, 539, "They propose town goals and recruit help.", muted);
    g.text(42, 567, "Their goal guides where new districts grow.", muted);
    if (l.until > world().tick)
      g.text(42, 599, "The next leader inherits today's goal.", gold, Font::Tiny);
    button({42, 613, 349, 36}, "Household records", [this, id = family.id] { openFamily(id, true); },
           false, "Review local support and outstanding duties.");
    return;
  }
  const auto seconds = std::max(0, (l.until - world().tick + tickRate - 1) / tickRate);
  const bool complete = l.target && l.progress == l.target;
  g.label(42, 361, complete ? "NEXT GOAL" : "DAILY GOAL");
  const auto state = !leader && l.until ? i18n::trf("Vacant    /    {} s left", seconds)
                     : complete         ? i18n::trf("Starts in {} s", seconds)
                     : !leader          ? std::string(i18n::tr("Appoint a leader first"))
                                        : i18n::trf("{} s left", seconds);
  g.text(391, 361, state, !leader ? muted : complete ? green : gold, Font::Tiny, Aln::Right);
  constexpr float widths[]{56, 59, 79, 76, 59};
  float x = 42.f;
  for (int i = 0; i < int(goals.size()); ++i) {
    button({x, 378, widths[i], 32}, goals[i], i == int(l.goal) ? Action{} : order(LeadershipOrder::Goal, i),
           i == int(l.goal), goalHints[i], appointed);
    x += widths[i] + 5;
  }
  if (l.target > 0) {
    g.text(42, 424, i18n::trf("{}    /    {} of {}", i18n::tr(goals[int(l.current)]), l.progress, l.target), cream,
           Font::Bold);
    g.text(391, 424, i18n::trf("{} {} met", l.completed, i18n::tr(l.completed == 1 ? "goal" : "goals")), muted,
           Font::Tiny, Aln::Right);
    g.rect({42, 436, 349, 4}, blue);
    g.rect({42, 436, 349.f * l.progress / l.target, 4}, green);
    const auto reason = !leader            ? "A new leader inherits this commitment."
                        : l.defenceOrder() ? "Watch target   /   One in three adults     >"
                        : complete         ? "Goal met. Choose the next priority above."
                                           : reasons[int(l.reason)];
    g.text(42, 452, fit(reason, 349, Font::Tiny), complete ? green : muted, Font::Tiny);
    hit(
        {42, 411, 349, 52},
        [this, goal = l.current] {
          if (goal == TownGoal::Defence) {
            roster = false;
            setPage(Page::Watch);
          } else if (goal == TownGoal::Housing)
            setPage(Page::Projects);
          else if (goal == TownGoal::Food)
            setPage(Page::Fields);
          else if (goal == TownGoal::Trade)
            setPage(Page::Trader);
        },
        goalHints[int(l.current)]);
  } else {
    g.text(42, 434, leader ? goalHints[int(l.goal)] : "The leader sets priorities and keeps their day job.",
           muted, Font::Tiny);
  }

  g.label(42, 471, "APPROACH");
  g.text(391, 471, i18n::trf("{} {}", l.refusals, i18n::tr(l.refusals == 1 ? "refusal" : "refusals")),
         l.refusals ? gold : muted, Font::Tiny, Aln::Right);
  for (int i = 0; i < int(styles.size()); ++i)
    button({42 + i * 88.5f, 486, 83.5f, 32}, styles[i],
           i == int(l.style) ? Action{} : order(LeadershipOrder::Style, i), i == int(l.style),
           styleHints[i], appointed);
  if (l.entrusted()) {
    const auto &b = l.budget;
    auto method =
        b.bonus ? i18n::trf("+{} per shift", b.bonus) : std::string(i18n::tr(complete ? "Offers closed" : "Persuade"));
    g.text(42, 535, i18n::trf("{}  /  {}  /  Tax {}%", i18n::tr(advice[int(b.reason)]), method, b.rate), cream,
           Font::Tiny);
  } else
    g.text(42, 535, styleHints[int(l.style)], cream, Font::Tiny);

  auto adjust = [&](float start, std::string_view text, LeadershipOrder verb, int value, int minimum,
                    int maximum, int change, bool enabledHere, std::string_view hint) {
    const bool tax = verb == LeadershipOrder::Tax;
    const float at = start + 55;
    g.text(start, 570, text, enabledHere ? cream : muted, Font::Body);
    button({at, 554, 29, 32}, "-", order(verb, value - change), false, hint,
           enabledHere && value > minimum);
    button({at + 83, 554, 29, 32}, "+", order(verb, value + change), false, hint,
           enabledHere && value < maximum);
    g.text(at + 56, 570, tax ? format("{}%", value) : std::to_string(value), enabledHere ? gold : muted,
           Font::Bold, Aln::Middle);
    hit({at + 30, 554, 52, 32}, {}, hint);
  };
  if (l.style != LeadershipStyle::Reward && !l.entrusted()) {
    g.text(42, 570, l.style == LeadershipStyle::Compel ? "Duty shifts" : "Volunteers", brass, Font::Bold);
  } else adjust(42, "Bonus", LeadershipOrder::Bonus, l.reward, 1, 5, 1,
         appointed && (l.style == LeadershipStyle::Reward || l.entrusted()),
         l.entrusted()
             ? "Maximum bonus for urgent or delayed work. Compulsion is never automatic."
             : "Reward pays this many coins in addition to normal wages. Errands have their own bonus.");
  adjust(224, "Tax", LeadershipOrder::Tax, l.tax, 0, 40, 5, appointed,
         l.entrusted() ? "Maximum tax. The leader reviews it at collection and eases it during hardship."
                       : "Collect daily tax on pay and bonuses. Market levies are separate.");
  if (l.entrusted())
    g.text(42, 603, i18n::trf("Bonus and tax limits. Payroll target {}.", l.budget.reserve), muted,
           Font::Tiny);
  else
    g.text(42, 603, "Tax protects savings and the next meal.", muted, Font::Tiny);

  const bool compel = l.style == LeadershipStyle::Compel;
  g.label(42, 632, compel ? "ON REFUSAL" : "HOUSEHOLDS");
  const auto &record = *std::ranges::max_element(t.families, {}, [](const Family &f) {
    return std::tuple{f.civic.duty, f.civic.refusals, 100 - f.civic.trust};
  });
  button(
      {178, 617, 111, 29}, l.duties ? i18n::trf("{} owed   >", l.duties) : std::string(i18n::tr("Records")),
      [this, id = record.id] { openFamily(id, true); }, false,
      "Review household taxes, fines and duties or pardon one family.");
  if (l.duties) button({297, 617, 94, 29}, "Pardon all", order(LeadershipOrder::Pardon, 0), false,
         "Release all households from outstanding compulsory duty.", appointed && l.duties > 0);
  if (!compel) {
    constexpr std::array districtHints{
        "Market and homes along the main road", "Reserve good ground for fields",
        "Fill gaps along residential lanes", "Cluster defenders near the gate", "Keep stalls near the market"};
    g.label(42, 664, "TOWN PLAN");
    g.text(42, 691, districtHints[int(l.current)], cream, Font::Body);
    hit({42, 651, 349, 56}, [this] { setPage(Page::Projects); },
        "Review building plans. Your own sites take priority.");
  } else for (int i = 0; i < int(penalties.size()); ++i)
    button({42 + i * 118.f, 654, 113, 32}, penalties[i], order(LeadershipOrder::Penalty, i),
           i == int(l.penalty), penaltyHints[i], appointed && compel);
  if (compel) g.text(42, 703, penaltyHints[int(l.penalty)],
         muted, Font::Tiny);
  divider(720);
  const auto totals = i18n::trf("Tax {}    /    Fines {}    /    Bonuses {}", l.taxes, l.fines, l.bonuses);
  g.mark(Mark::Coin, {53, 739}, 21, gold);
  g.text(72, 739, fit(totals, 319, Font::Tiny), cream, Font::Tiny);
  hit(
      {42, 722, 349, 32}, [this] { setPage(Page::Accounts); },
      "Total coins collected and paid. Inspect the town accounts.");
  const auto &e = t.errand;
  const bool posted = e.active() || e.stage == ErrandStage::Offered;
  button(
      {42, 755, 349, 29}, posted ? fit(i18n::trf("Errand    /    {}", errandTitle()), 330) : std::string(i18n::tr("Return to town overview")),
      [this] { setPage(Page::Town); }, false, "Check project progress, requests and household needs");
}
} // namespace battle::rts
