#include "ambitions.hpp"
#include "community.hpp"
#include <format>

namespace battle::rts {
namespace {
using Wish = Ambitions::Wish;
using Goal = Ambitions::Goal;

// Build this small catalogue once per town, never once per bid. A new
// arrival can choose to learn a craft that actually exists in town.
struct Opportunities {
  std::array<bool, kinds> sites{};
  Opportunities(const World &w, int player) {
    for (int id : w.structures) {
      const auto &b = w.objects[id];
      if (b.owner == player && b.alive() && b.complete())
        sites[int(b.kind)] = true;
    }
  }
  bool has(Kind k) const { return sites[int(k)]; }
  bool offered(Job job) const {
    using enum Kind;
    switch (job) {
    case Job::Build:
    case Job::Food:
    case Job::Timber:
    case Job::Stone:
      return true;
    case Job::Sow:
      return has(Farm);
    case Job::Cook:
      return has(Town) && has(Farm);
    case Job::Ore:
      return has(Depot);
    case Job::Smith:
      return has(Forge);
    case Job::Trade:
      return has(Market);
    case Job::Shepherd:
      return has(Pasture);
    case Job::Weave:
      return has(Weaver);
    case Job::Tan:
      return has(Tannery);
    case Job::Tailor:
      return has(Tailor) && has(Market);
    case Job::Watch:
      return has(Barracks);
    case Job::Archer:
      return has(Range);
    default:
      return false;
    }
  }
};

Goal choose(const World &w, const TownView &t, const Resident &r, const Opportunities &town) {
  const auto &f = t.families[r.family];
  Goal g{r.id, f.id};
  g.began = w.tick;
  // A visit, an assignment, or a skipped scheduling pass cannot reroll
  // an intention. Replay rebuilds it from the same settlement history.
  const auto seed = w.personSeed(r.id);
  const uint32_t roll =
      hash(seed * 271u + uint32_t(w.tick) * 97u + uint32_t(f.id) * 43u + uint32_t(r.earned) * 31u);
  auto savings = [&] {
    g.wish = Wish::Savings;
    g.baseline = r.earned;
    g.target = 3 + int(roll % 4);
    return g;
  };
  if (military(w.objects[r.id].kind))
    return savings();
  const int pick = int(roll % 100);
  if (pick < 22 || (f.coins <= f.policy.savings && pick < 40))
    return savings();
  if (pick < 42) {
    g.wish = Wish::Provision;
    g.job = f.pantry < 3 || (!f.cold && (roll & 128u)) ? Job::Food : Job::Timber;
    g.target = 4 + int((roll >> 10) % 4);
    return g;
  }
  if (pick < 56 && (!f.house || !f.children.empty())) {
    g.wish = Wish::Home;
    g.job = Job::Build;
    g.target = 4 * tickRate;
    return g;
  }
  if ((f.memory > 0 || pick < 69) && jobAllowed(Job::Watch, seed) &&
      (town.has(Kind::Range) || town.has(Kind::Barracks))) {
    g.wish = Wish::Watch;
    g.job = town.has(Kind::Range) && jobAllowed(Job::Archer, seed) &&
                    (!town.has(Kind::Barracks) || (roll & 512u))
                ? Job::Archer
                : Job::Watch;
    g.target = 1;
    return g;
  }
  if (pick >= 90 && !f.memory) {
    g.wish = Wish::Explore;
    g.job = Job::Explore;
    g.target = 1;
    return g;
  }
  if (r.skills.total() >= w.config.skills.total)
    return savings();
  int best = -1;
  for (int i = 1; i < int(Job::Explore); ++i) {
    auto job = Job(i);
    if (!town.offered(job) || !jobAllowed(job, seed))
      continue;
    int skill = int(skillFor(job));
    if (skill >= skillCount || r.skills.rank[skill] >= w.config.skills.perSkill)
      continue;
    int score = int(hash(roll + uint32_t(i) * 337u) % 40) + r.skills.inherited[skill] * 8 +
                r.skills.practice[skill] / 5;
    if (score <= best)
      continue;
    best = score;
    g.job = job;
    g.baseline = int(r.skills.rank[skill]) * 100 + r.skills.practice[skill];
    g.target = 100 - r.skills.practice[skill];
  }
  return best < 0 ? savings() : g;
}

bool outdated(const World &w, const Resident &r, const Goal &g, const Opportunities &town) {
  if (g.done())
    return w.tick - g.completed >= Community::day / 8;
  if (w.tick - g.began >= Community::day * (g.progress ? 2 : 1))
    return true;
  if (military(w.objects[r.id].kind) && g.wish != Wish::Savings)
    return true;
  if (g.wish == Wish::Study && r.skills.total() >= w.config.skills.total)
    return true;
  if (g.wish == Wish::Study || g.wish == Wish::Watch)
    return !town.offered(g.job) || !jobAllowed(g.job, w.personSeed(r.id));
  return false;
}
} // namespace

const Ambitions::Goal *Ambitions::find(int resident) const {
  auto it = std::ranges::lower_bound(goals, resident, {}, &Goal::resident);
  return it != goals.end() && it->resident == resident ? &*it : nullptr;
}

void Ambitions::refresh(const World &w, const TownView &t, int player, bool urgent) {
  // Two meals for every adult and child. Count only food already at home,
  // never a purchase in transit or a promised share of a harvest.
  int mouths = int(t.adults.size());
  mealBalance.resize(t.families.size());
  for (size_t i = 0; i < t.families.size(); ++i) {
    const auto &f = t.families[i];
    int children = int(f.children.size());
    mouths += children;
    const auto *chest = t.chest(f.house);
    mealBalance[i] = f.pantry + (chest ? chest->stock[Resource::Food] : 0) - 2 * children;
  }
  for (const auto &r : t.adults)
    mealBalance[r.family] -= 2;
  suspended = urgent || w.sides[player].stock[0] < 2 * mouths || !t.plans.empty() ||
              t.watch.alert(w.tick) || t.war.threatened() ||
              (t.leader.active() && t.leader.reason == GoalReason::Directed) ||
              std::ranges::any_of(t.bonus, [](int bonus) { return bonus > 0; });
  Opportunities town(w, player);
  // Adult IDs only grow. Compact deaths in one pass without changing
  // the goal of a surviving adult whose family index moved.
  std::erase_if(goals, [&](const Goal &g) { return !w.valid(g.resident); });
  if (goals.capacity() < t.adults.size())
    goals.reserve(w.config.limit);
  for (size_t i = 0; i < t.adults.size(); ++i) {
    const auto &r = t.adults[i];
    if (i == goals.size())
      goals.push_back(choose(w, t, r, town));
    else if (goals[i].resident != r.id || goals[i].family != t.families[r.family].id ||
             outdated(w, r, goals[i], town))
      goals[i] = choose(w, t, r, town);
    // Soldiers collect an actual watch payroll outside the worker shift
    // path. Count earned pay once, excluding grants and family inheritance.
    auto &g = goals[i];
    const auto &f = t.families[r.family];
    if (!g.done() && g.wish == Wish::Savings && military(w.objects[r.id].kind)) {
      g.progress = std::clamp(r.earned - g.baseline, 0, g.target);
      if (g.progress == g.target && f.coins - f.civic.levy / 100 >= f.policy.savings + 2)
        g.completed = w.tick;
    }
  }
  goals.resize(t.adults.size());
}

const Ambitions::Goal *Ambitions::voluntary(const World &w, const TownView &t, const Resident &r,
                                            const Object &u) const {
  if (suspended || u.controlled() || u.kind != Kind::Worker || !u.active() || u.enemy ||
      r.choice != Job::Auto || r.manualUntil > w.tick || r.freeUntil > w.tick ||
      r.preference != Job::Auto || r.post.duty != Duty::None || r.visit.active() || r.fitting ||
      r.agreement.active() || t.market.office.resident == r.id ||
      (t.errand.active() && t.errand.resident == r.id))
    return nullptr;
  const auto &family = t.families[r.family];
  if (family.civic.duty || family.hunger || family.cold || !family.pantry ||
      size_t(r.family) >= mealBalance.size() || mealBalance[r.family] < 0)
    return nullptr;
  const auto *g = find(r.id);
  return g && !g->done() && g->family == family.id ? g : nullptr;
}

int Ambitions::influence(const World &w, const TownView &t, const Resident &r, const Object &u, Job job,
                         int site) const {
  auto *g = voluntary(w, t, r, u);
  if (!g || !w.valid(site) || !jobAllowed(job, w.personSeed(r.id)))
    return 0;
  // Less than a single coin of an advertised bonus. The scheduler has
  // already checked capacity, materials, requests and available sites.
  int nudge = g->progress ? 6 : 4;
  switch (g->wish) {
  case Wish::Home:
    return job == Job::Build && residence(w.objects[site].kind) ? nudge : 0;
  case Wish::Study:
    return job == g->job ? nudge : skillFor(job) == skillFor(g->job) ? 2 : 0;
  case Wish::Provision:
  case Wish::Watch:
    return job == g->job ? nudge : 0;
  case Wish::Savings: {
    auto &stock = w.sides[u.owner].stock;
    return std::min(nudge, 2 * t.shiftPay(r, job, stock[3], stock[0]).coins);
  }
  default:
    return 0;
  }
}

Job Ambitions::outing(const World &w, const TownView &t, const Resident &r, const Object &u) const {
  const auto *g = voluntary(w, t, r, u);
  auto &f = t.families[r.family];
  if (!g || f.pantry < 3)
    return Job::Auto;
  if (g->wish == Wish::Explore && !f.memory)
    return Job::Explore;
  if (g->wish == Wish::Provision || (g->wish == Wish::Study && harvest(g->job)))
    return g->job;
  return Job::Auto;
}

// Called once after successful settlement, after actual experience, wages
// and delivery have posted. No extra money, inventory or skill is granted.
void Ambitions::settled(const World &w, const TownView &t, const Resident &r, const Object &u,
                        int previousIncome) {
  auto it = std::ranges::lower_bound(goals, r.id, {}, &Goal::resident);
  if (it == goals.end() || it->resident != r.id || it->done() || it->family != t.families[r.family].id ||
      !u.alive())
    return;
  const auto &a = r.agreement;
  if (!a.active() || a.ticket <= it->lastTicket || a.begin < it->began)
    return;
  auto &g = *it;
  g.lastTicket = a.ticket;
  switch (g.wish) {
  case Wish::Study: {
    int skill = int(skillFor(g.job));
    if (skillFor(g.job) != skillFor(r.job))
      return;
    g.progress =
        std::max(g.progress, int(r.skills.rank[skill]) * 100 + r.skills.practice[skill] - g.baseline);
    break;
  }
  case Wish::Home:
    if (r.job != Job::Build || !w.valid(r.workplace) || !residence(w.objects[r.workplace].kind))
      return;
    g.progress += a.progress;
    break;
  case Wish::Provision:
    if (!a.personal() || r.job != g.job || a.stage != Delivery::Returning || !a.progress)
      return;
    g.progress += std::min(a.progress, r.possessions[a.good]);
    break;
  case Wish::Savings: {
    auto &f = t.families[r.family];
    g.progress += std::max(0, r.earned - previousIncome);
    if (f.coins - f.civic.levy / 100 < f.policy.savings + 2)
      return;
    break;
  }
  case Wish::Watch:
    if (r.job == g.job && a.training() && u.kind == (g.job == Job::Archer ? Kind::Bowman : Kind::Guard))
      ++g.progress;
    break;
  case Wish::Explore:
    if (r.job == Job::Explore && a.personal() && u.order.task == Task::Idle)
      ++g.progress;
    break;
  }
  if (g.progress >= g.target) {
    g.progress = g.target;
    g.completed = w.tick;
  }
}

std::string ambitionClue(const TownView &t, const Resident &subject) {
  auto *resident = t.find(subject.id);
  if (!resident)
    return {};
  const auto &r = *resident;
  using std::format;
  for (auto it = t.history.rbegin(); it != t.history.rend(); ++it) {
    if (it->resident != r.id)
      continue;
    switch (it->reason) {
    case Entry::Scouted:
      return "Scouted beyond town";
    case Entry::Gathered:
      if (it->quantity)
        return format("Brought home {} {}", it->quantity, name(it->good));
      break;
    case Entry::Supplied:
      return "Supplied another household";
    case Entry::Equipped:
      return "Joined the watch";
    case Entry::Forged:
      return "Forged a suit of armour";
    case Entry::Tailored:
      return "Filled a clothing order";
    case Entry::Sown:
      return format("Planted {}", name(it->good));
    case Entry::Cooked:
      return format("Cooked {} meals", it->quantity);
    case Entry::Sheared:
      return "Sheared a sheep";
    case Entry::Woven:
      return "Wove cloth for the town";
    case Entry::Built:
      if (it->quantity > 0)
        return "Worked on a building";
      break;
    default:
      break;
    }
  }
  int best = -1, practice = 0;
  for (int i = 0; i < skillCount; i++) {
    const int learnt = (int(r.skills.rank[i]) - r.skills.inherited[i]) * 100 + r.skills.practice[i];
    if (learnt > practice) {
      best = i;
      practice = learnt;
    }
  }
  if (best >= 0)
    return practice >= 100 ? format("Learned {} on the job", name(Skill(best)))
                           : format("Practising {}", name(Skill(best)));
  if (r.earned > 0)
    return format("Earned {} for home", r.earned);
  if (r.agreement.personal() && r.job == Job::Explore)
    return "Exploring beyond town";
  if (r.agreement.personal() && harvest(r.job))
    return format("Seeking {} for home", name(r.agreement.good));
  return {};
}
} // namespace battle::rts
