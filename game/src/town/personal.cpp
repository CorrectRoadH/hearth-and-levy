#include "community.hpp"
#include "personal.hpp"

namespace battle::rts {
namespace {
using enum Resource;
using Activity = PersonalTime::Activity;
constexpr int tuition = 1;
constexpr int duration = 5 * tickRate;

Job taught(Kind site) {
  using enum Kind;
  switch (site) {
  case Forge: return Job::Smith;
  case Weaver: return Job::Weave;
  case Tailor: return Job::Tailor;
  case Tannery: return Job::Tan;
  case Barracks: return Job::Watch;
  case Range: return Job::Archer;
  case Market: return Job::Trade;
  case Town: return Job::Cook;
  default: return Job::Auto;
  }
}

bool mayStudy(const World& w, const Resident& r, Job job) {
  return job != Job::Auto && jobAllowed(job, w.personSeed(r.id)) &&
         r.skills.total() < w.config.skills.total && r.skills.level(job) < w.config.skills.perSkill;
}

bool canPay(const TownView& t, const Family& family, const HouseholdStock& stock) {
  if (family.policy.trade == Shopping::Closed || family.hunger || family.cold ||
      stock.meals.stored < 2 * stock.people || stock.fuel.stored < stock.fuel.goal)
    return false;
  const int keep = family.policy.savings + family.civic.levy / 100 + stock.people * t.foodPrice;
  return family.coins >= keep + tuition;
}
} // namespace

bool completeLesson(World& w, TownView& t, const Resident& r, const Object& u) {
  const auto& a = r.agreement;
  if (!isLesson(r) || !u.alive() || !w.valid(u.inside) || r.workplace != u.inside ||
      a.price != tuition || a.progress < duration || w.tick > a.due || t.watch.alert(w.tick) ||
      t.war.threatened() || !mayStudy(w, r, r.job))
    return false;
  const auto& school = w.objects[u.inside];
  auto& family = t.families[r.family];
  if (school.owner != u.owner || !school.complete() || taught(school.kind) != r.job ||
      !w.valid(family.house) || !canPay(t, family, t.provisions(w)[r.family]))
    return false;
  // Meals, taxes or a family emergency may have consumed yesterday's
  // surplus on the walk here. Charge only on a completed, funded lesson.
  family.coins -= a.price;
  w.sides[u.owner].stock[3] += a.price;
  t.log(w.tick, r, Entry::Studied, Gold, 0, a.price);
  return true;
}

uint64_t PersonalTime::digest(uint64_t value) const {
  auto put = [&](auto n) { value = (value ^ uint64_t(n)) * 1099511628211ull; };
  put(days.size());
  for (const auto& d : days) {
    put(d.resident); put(d.family); put(d.morning); put(d.next);
    put(d.turns); put(d.ticket); put(d.activity);
  }
  return value;
}

void PersonalTime::refresh(const World& w, const TownView& t, int player, bool urgent) {
  openings = 0;
  const int hour = Community::hour(w.tick);
  if (hour < 6 || hour >= 16 || t.adults.empty() || urgent || !t.plans.empty() ||
      t.watch.alert(w.tick) || t.war.threatened() || t.war.mobilising() || t.market.request.quantity ||
      (t.leader.active() && t.leader.reason == GoalReason::Directed) ||
      std::ranges::any_of(t.bonus, [](int amount) { return amount > 0; }))
    return;

  // Residents can die, come of age or start a new family between two
  // openings. Tracks follow stable person and household IDs, not indices.
  const int morning = w.tick - w.tick % Community::day;
  busy.assign(t.families.size(), false);
  int workers = 0, occupied = 0, mouths = int(t.adults.size());
  for (const auto& f : t.families)
    mouths += int(f.children.size());
  if (w.sides[player].stock[0] < 2 * mouths)
    return;
  size_t read = 0;
  for (size_t i = 0; i < t.adults.size(); ++i) {
    const auto& r = t.adults[i];
    const int home = t.families[r.family].id;
    while (read < days.size() && days[read].resident < r.id)
      ++read;
    Day d;
    if (read < days.size() && days[read].resident == r.id)
      d = days[read++];
    if (d.resident != r.id || d.family != home || d.morning != morning) {
      const auto offset = hash(w.personSeed(r.id) + uint32_t(morning) * 29u);
      d = {r.id, home, morning, morning + tickRate * (8 + int(offset % 10u))};
    }
    if (i < days.size()) days[i] = d;
    else days.push_back(d);
    if (r.visit.active() || r.agreement.personal() || r.agreement.client)
      busy[r.family] = true;
    if (d.ticket && r.agreement.ticket == d.ticket)
      ++occupied;
    if (w.objects[r.id].kind == Kind::Worker && !r.directed && r.choice == Job::Auto)
      ++workers;
  }
  days.resize(t.adults.size());
  // Keep most of the workforce available to the civic scheduler. Other
  // family members continue their ordinary shifts and market routines.
  openings = std::clamp(workers / 6, 1, 8) - occupied;
  if (openings <= 0)
    return;
  stores = t.provisions(w);
  schools.clear();
  for (int id : w.structures) {
    const auto& b = w.objects[id];
    if (b.owner == player && b.active() && b.complete() && taught(b.kind) != Job::Auto)
      schools.push_back(id);
  }
  for (const auto& r : t.adults)
    if (isLesson(r)) std::erase(schools, r.workplace);
}

bool Community::personalTurn(TownView& t, Resident& r, Object& u, HarvestClaims& claims) {
  auto& cycle = personalTime[u.owner];
  if (cycle.openings <= 0 || !u.active() || u.kind != Kind::Worker || u.controlled() || u.load ||
      u.enemy || u.recon || u.levy || r.directed || r.equipping || r.manualUntil || r.freeUntil ||
      r.choice != Job::Auto || r.preference != Job::Auto || r.post.duty != Duty::None ||
      r.fitting || r.visit.active() || r.agreement.active() || r.id == t.market.office.resident ||
      (t.errand.active() && t.errand.resident == r.id) || cycle.busy[r.family])
    return false;

  auto& plan = cycle.days[&r - t.adults.data()];
  const auto& family = t.families[r.family];
  if (w.tick < plan.next || plan.turns >= 3 || !w.valid(family.house) || family.civic.duty ||
      (r.lastOuting >= 0 && w.tick - r.lastOuting < 5 * tickRate))
    return false;
  const auto& home = w.objects[family.house];
  const auto& supply = cycle.stores[r.family];
  const auto seed = hash(w.personSeed(r.id) + uint32_t(plan.morning) * 17u + uint32_t(plan.turns) * 379u);
  // Limit retries when every suitable site is busy. Even an interrupted
  // trip uses the break, so a repeated order cannot reroll the same hour.
  plan.next = w.tick + 4 * tickRate;
  auto chose = [&](Activity activity) {
    plan.activity = activity;
    plan.ticket = r.agreement.ticket;
    ++plan.turns;
    plan.next = w.tick + (15 + int(seed % 6)) * tickRate;
    cycle.busy[r.family] = true;
    --cycle.openings;
    return true;
  };
  const int remaining = 68 - (w.tick - plan.morning) / tickRate;
  auto feasible = [&](const Object& site) {
    const float trip = distance(u.p, site.p) + distance(site.p, home.p);
    return trip <= std::min(32.f, float(remaining - 7));
  };

  // Solve unmet needs after the market has tried purchases. Respect real
  // stock in transit, chest space and the grace period on a recent gift.
  for (auto good : {Food, Wood}) {
    const auto& need = good == Food ? supply.meals : supply.fuel;
    if (need.incoming || !need.need())
      continue;
    if (r.possessions[good] && w.tick >= r.tradeAfter && feasible(home)) {
      const auto* chest = t.chest(family.house);
      const int room = chest ? chestLimit(home.kind) - chest->used() - t.reservedSpace(home.id) : 0;
      const int n = std::min({r.possessions[good], need.need(), room});
      if (n > 0) {
        Visit deposit{Allocation::Deposit, home.id, home.id};
        deposit.automatic = true;
        deposit.good = good;
        deposit.quantity = n;
        r.possessions[good] -= n;
        beginVisit(r, u, deposit);
        return chose(Activity::Provisions);
      }
    }
    if (!need.shortage() || (good == Food && need.stored >= 2 * supply.people))
      continue;
    const auto job = gathering(good);
    int site = wildSource(u.owner, u.p, job, family.memory ? 12 : 19, &claims);
    if (site && feasible(w.objects[site]) && accept(r, u, job, site, true, 0, &claims)) {
      claims.record(r, u);
      return chose(Activity::Forage);
    }
  }

  if (family.hunger || family.cold || supply.meals.stored < supply.people)
    return false;
  // A damaged household can claim a real repair shift on its own roof.
  // The ordinary charter still has to cover wages and construction inputs.
  if (home.hp < home.maxHp && home.complete() && feasible(home) &&
      w.sides[u.owner].stock[1] > fieldReserve(u.owner, t) &&
      std::ranges::none_of(t.adults, [&](const Resident& other) { return other.workplace == home.id; }) &&
      accept(r, u, Job::Build, home.id)) {
    callForWork(r, u);
    return chose(Activity::Repair);
  }
  if ((t.market.household[Wood] || t.market.household[Food]) && plan.activity != Activity::Neighbour &&
      commission(r, u, claims)) {
    // The buyer's order began after the cached household totals were read.
    // Do not send a relative out for the same shortage in this pass.
    const auto* buyer = t.household(r.agreement.client);
    if (buyer) cycle.busy[buyer - t.families.data()] = true;
    return chose(Activity::Neighbour);
  }

  // An apprentice actually walks into a working shop. Prefer a trade they
  // have started learning, vary the choice between days and leave time for
  // the return journey. One student per shop keeps the workroom available.
  const auto* goal = ambitions[u.owner].find(r.id);
  const bool study = goal && !goal->done() && (goal->wish == Ambitions::Wish::Study ||
                                               goal->wish == Ambitions::Wish::Watch);
  int school = 0, best = -1000;
  if (plan.activity != Activity::Practice && canPay(t, family, supply) && (study || seed % 3 != 0)) {
    for (int id : cycle.schools) {
      const auto& b = w.objects[id];
      const Job job = taught(b.kind);
      if (!feasible(b) || !mayStudy(w, r, job))
        continue;
      const int skill = int(skillFor(job));
      int score = int(hash(seed + 43u * uint32_t(id)) % 13) + r.skills.practice[skill] / 8 +
                  2 * r.skills.inherited[skill] - int(distance(u.p, b.p));
      if (study && skillFor(goal->job) == Skill(skill))
        score += 24;
      if (score <= best)
        continue;
      school = id;
      best = score;
    }
  }
  if (school) {
    std::erase(cycle.schools, school);
    const auto& b = w.objects[school];
    auto& a = r.agreement;
    a = {};
    a.pact = Pact::Personal;
    a.good = Gold;
    a.price = tuition;
    a.begin = r.since = w.tick;
    a.due = w.tick + tickRate * (12 + int(std::ceil(distance(u.p, b.p))));
    a.quota = duration;
    a.ticket = t.nextTicket++;
    r.job = taught(b.kind);
    r.workplace = school;
    t.log(w.tick, r, Entry::Personal, Gold, 0);
    w.issue(u, {Task::Garrison, school, b.p});
    return chose(Activity::Practice);
  }

  // Use the same visible sources, scouting limits, danger memory and
  // reservation map as ordinary outings. A poor household can still learn
  // by doing, with credit only for actual delivery or a completed walk.
  if (remaining >= 22 && plan.activity != Activity::Forage && outing(r, u, true, claims))
    return chose(r.job == Job::Explore ? Activity::Explore : Activity::Forage);
  return false;
}
} // namespace battle::rts
