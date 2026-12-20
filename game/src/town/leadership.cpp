#include "community.hpp"

namespace battle::rts {
namespace {
using enum TownGoal;

void changeTrust(Family &f, int delta) {
  f.civic.trust = std::clamp(f.civic.trust + delta, 0, 100);
}

TownGoal buildGoal(const World &w, int workplace) {
  if (w.valid(workplace)) {
    auto site = w.objects[workplace].kind;
    if (fortification(site) || site == Kind::Tower || site == Kind::Barracks || site == Kind::Range)
      return Defence;
  }
  return Housing;
}

bool contributes(const World &w, TownGoal goal, Job job, int workplace) {
  if (job == Job::Build)
    return buildGoal(w, workplace) == goal;
  switch (goal) {
  case Food:
    return job == Job::Cook || job == Job::Food || job == Job::Sow;
  case Housing:
    return job == Job::Timber || job == Job::Stone;
  case Defence:
    return job == Job::Smith || job == Job::Watch || job == Job::Archer || job == Job::Ore;
  case Trade:
    return job == Job::Trade;
  default:
    return false;
  }
}

int familySize(const TownView &t, int family) {
  int mouths = int(t.families[family].children.size());
  for (auto &person : t.adults)
    mouths += person.family == family;
  return mouths;
}
} // namespace

void TownView::pay(Resident &r, int coins) {
  auto &f = families[r.family];
  // Set aside one coin in four once the household is secure. No second
  // wage is minted. Residents can spend this share independently.
  const int savings=std::min({(r.earned+coins)/4-r.earned/4,std::max(0,40-r.pocket),
                               std::max(0,f.coins+coins-36-f.policy.savings)});
  f.coins += coins-savings;
  r.pocket += savings;
  r.earned += coins;
  // Fix the rate when income is earned. Keep hundredths of a coin between
  // days, so ten one-coin shifts and one ten-coin shift have the same tax.
  if (leader.resident)
    f.civic.levy += coins * leader.rate();
}

void Community::pollFamilies(TownView &t) {
  auto &l = t.leader;
  l.supporters = l.duties = 0;
  int total = 0;
  for (const auto &f : t.families) {
    total += f.civic.trust;
    l.supporters += f.civic.trust >= 50;
    l.duties += f.civic.duty;
  }
  l.trust = t.families.empty() ? 0 : total / int(t.families.size());
}

void Community::setGoal(int player) {
  auto &t = towns[player];
  auto &l = t.leader;
  auto &s = w.sides[player];
  int mouths = int(t.adults.size());
  bool unhoused = false, hungry = false;
  for (auto &f : t.families) {
    mouths += int(f.children.size());
    unhoused |= !f.house;
    hungry |= f.hunger > 0;
  }
  const auto previous = l.current;
  l.current = l.goal;
  l.reason = GoalReason::Directed;
  auto choose = [&](TownGoal which, GoalReason reason) {
    l.current = which;
    l.reason = reason;
  };
  if (l.goal == Auto) {
    const bool danger = t.war.mobilising() || t.watch.alert(w.tick);
    const bool mobilise = w.count(player, Kind::Barracks) || w.count(player, Kind::Forge);
    if (hungry || s.stock[0] < mouths)
      choose(Food, GoalReason::Hunger);
    else if (danger && mobilise)
      choose(Defence, GoalReason::Danger);
    else if (unhoused)
      choose(Housing, GoalReason::Shelter);
    else if (!t.plans.empty() || s.stock[1] < spec(Kind::Farm).cost[1])
      choose(Housing, GoalReason::Works);
    else if (w.count(player, Kind::Market) && t.market.open &&
             (s.stock[3] < mouths || t.market.request.quantity || t.market.office.resident))
      choose(Trade, GoalReason::Trade);
    else if (mobilise && (t.watchReport(w, player).vacancies() || !t.armoury[Resource::Sword]))
      choose(Defence, GoalReason::Watch);
    else
      choose(s.stock[0] < 2 * mouths ? Food : Housing, GoalReason::Reserve);
  }
  // A change between Auto and the current objective is not a new
  // assignment. Neither deadlines nor quotas move with the office.
  if (l.until && l.current == previous)
    return;
  switch (l.current) {
  case Food:
    l.target = std::max(12, mouths * 2);
    break;
  case Housing:
    l.target = std::max(15, mouths);
    break;
  case Defence:
    l.target = std::clamp(1 + mouths / 19, 1, 10);
    break;
  case Trade:
    l.target = std::clamp(1 + mouths / 48, 1, 4);
    break;
  default:
    l.target = 0;
    break;
  }
  l.progress = 0;
  if (!l.until)
    l.until = w.tick + day;
}

// A tax decision lasts until the next collection or an explicit change to
// the player's ceiling. Bonus offers can follow events during the day.
void Community::reviewBudget(int player, bool setRate) {
  auto &t = towns[player];
  auto &l = t.leader;
  auto &b = l.budget;
  if (!l.entrusted()) {
    // A vacant office keeps the reviewed rate for a successor until
    // collection. Nobody assesses new tax while the post is vacant.
    const int prior = !setRate && l.until && l.style == LeadershipStyle::Entrust ? b.rate : 0;
    b = {};
    b.rate = prior;
    return;
  }

  const auto &side = w.sides[player];
  int distressed = 0;
  bool hungry = false;
  int people = int(t.adults.size());
  for (const auto &f : t.families) {
    distressed += f.hunger || f.cold;
    hungry |= f.hunger > 0;
    people += int(f.children.size());
  }
  // Keep one watch payday and a working purse for ordinary contracts.
  // This is a floor for discretionary premiums, not a lock on town funds.
  b.reserve = std::max(12, int(t.adults.size()) + t.watchReport(w, player).payroll);
  const int free = side.stock[3] - b.reserve;
  if (setRate) {
    bool relief = l.trust < 50 || (distressed && 5 * distressed >= int(t.families.size()));
    b.rate = relief ? 0 : free < 0 ? l.tax : std::min(l.tax, free < b.reserve ? 10 : 5);
  }

  b.bonus = 0;
  const int elapsed = day - (l.until - w.tick);
  if (!l.active())
    b.reason = BudgetReason::Complete;
  else if (free < 1)
    b.reason = BudgetReason::Payroll;
  else {
    // Give an ordinary shift a chance before paying to catch up. Compare
    // progress with elapsed time, allowing a sixth of a day for travel.
    int offer = l.reward;
    if (l.current == Food && (hungry || side.stock[0] < people))
      b.reason = BudgetReason::Food;
    else if (l.current == Defence && (t.war.mobilising() || t.watch.alert(w.tick)))
      b.reason = BudgetReason::Threat;
    else if ((elapsed - day / 6) * l.target > l.progress * day)
      b.reason = BudgetReason::Behind;
    else if (l.trust < 50) {
      b.reason = BudgetReason::Trust;
      offer = (offer + 1) / 2;
    } else {
      b.reason = BudgetReason::Steady;
      return;
    }
    b.bonus = std::min(free, offer);
  }
}

void Community::appoint(int player, int resident) {
  auto &t = towns[player];
  auto &l = t.leader;
  const bool opening = !l.until;
  l.resident = resident;
  ++l.serial;
  // The promise belongs to the town. Replacing or dismissing the
  // incumbent cannot reset the clock or farm another success today.
  if (resident && !l.until)
    setGoal(player);
  pollFamilies(t);
  reviewBudget(player, opening);
}

std::string Community::leaderOrder(int player, const Command &c) {
  auto &t = towns[player];
  auto &l = t.leader;
  if (!c.ids.empty() || c.p != Point{} || c.value >= int(LeadershipOrder::Count) || c.rate ||
      c.serial != l.serial)
    return "The council has changed. Check the current order.";
  auto action = LeadershipOrder(c.value);
  int n = c.target;
  if (action == LeadershipOrder::Appoint) {
    if (n == l.resident || (n && (!w.valid(n) || w.objects[n].owner != player || !t.find(n))))
      return "Choose a different living resident from this town.";
    appoint(player, n);
    return {};
  }
  if (!l.resident || !w.valid(l.resident))
    return "Appoint a leader first.";
  switch (action) {
  case LeadershipOrder::Goal:
    if (n >= int(TownGoal::Count) || n == int(l.goal))
      return "Choose a different town goal.";
    l.goal = TownGoal(n);
    if (l.active())
      setGoal(player); // Once fulfilled this choice is for tomorrow.
    break;
  case LeadershipOrder::Style:
    if (n >= int(LeadershipStyle::Count) || n == int(l.style))
      return "Choose how to ask for work.";
    l.style = LeadershipStyle(n);
    break;
  case LeadershipOrder::Bonus:
    if (n < 1 || n > 5)
      return "Choose a bonus of one to five coins.";
    l.reward = n;
    break;
  case LeadershipOrder::Tax:
    if (n > 40 || n % 5)
      return "Set the rate in steps of five, up to 40 percent.";
    if (l.tax == n)
      return "That tax rate is already in force.";
    l.tax = n;
    break;
  case LeadershipOrder::Penalty:
    if (n >= int(Penalty::Count))
      return "Choose a response to refusal.";
    l.penalty = Penalty(n);
    break;
  case LeadershipOrder::Pardon: {
    // A specific family is addressed by permanent ID, never its position
    // in the directory. Zero grants the town-wide pardon.
    auto *family = n ? t.household(n) : nullptr;
    if (!l.duties || (n && (!family || !family->civic.duty)))
      return "No outstanding shifts to pardon.";
    for (auto &f : t.families) {
      if (!f.civic.duty || (n && f.id != n))
        continue;
      f.civic.duty = 0;
      ++f.civic.pardoned;
      changeTrust(f, 2);
      t.log(w.tick, {0, int(&f - t.families.data())}, Entry::CivicPardon, Resource::Gold, 0);
    }
    for (auto &r : t.adults)
      if (!n || t.families[r.family].id == n)
        r.agreement.conscripted = false;
    pollFamilies(t);
    break;
  }
  default:
    return "Choose a council order.";
  }
  reviewBudget(player, action == LeadershipOrder::Style || action == LeadershipOrder::Tax);
  ++l.serial;
  return {};
}

void Community::levy(int player) {
  auto &t = towns[player];
  auto &l = t.leader;
  std::vector<int> adults(t.families.size());
  for (auto &r : t.adults)
    ++adults[r.family];
  for (size_t i = 0; i < t.families.size(); ++i) {
    auto &f = t.families[i];
    auto &a = f.civic;
    int due = a.levy / 100;
    a.levy %= 100;
    int paid = std::min(due, f.spareCoins(adults[i] + int(f.children.size()), t.foodPrice));
    a.waived += due - paid;
    if (paid) {
      f.coins -= paid;
      w.sides[player].stock[3] += paid;
      l.taxes += paid;
      a.taxes += paid;
      t.log(w.tick, {0, int(i)}, Entry::TreasuryTax, Resource::Gold, 0, paid);
    }
    if (l.resident || l.until || paid) {
      int well = (f.hunger || f.cold || !f.house) ? -3 : 1;
      changeTrust(f, well - (paid ? std::min(6, paid / 3 + 1) : 0));
    }
  }
}

void Community::govern(int player) {
  auto &t = towns[player];
  auto &l = t.leader;
  if (w.tick % day == 0)
    levy(player);
  if (!l.resident && (w.config.map == Map::Frontier || w.config.slots[player].hero) && w.config.slots[player].delegated() && !t.adults.empty()) {
    // Incumbents have no immunity in battle. Replacement is drawn from
    // survivors in this town, without creating a new person or occupation.
    auto best = std::ranges::max_element(t.adults, {}, [&](const Resident &r) {
      return r.id==t.hero.resident?-1:t.families[r.family].civic.trust + r.skills.level(Job::Trade) * 3;
    });
    if (!l.serial) {
      const auto seat = w.config.slots[player].seat;
      l.style = LeadershipStyle::Entrust;
      l.tax = seat == Seat::Easy ? 0 : seat == Seat::Hard ? 15 : 10;
    }
    appoint(player, best->id);
  }
  if (l.until && w.tick >= l.until) {
    if (l.progress < l.target) {
      for (auto &f : t.families)
        changeTrust(f, -2);
      w.notify(player, "The town missed its daily goal.", w.sides[player].capital);
    }
    l.current = Auto;
    l.reason = GoalReason::Directed;
    l.target = l.progress = l.until = 0;
    if (l.resident)
      setGoal(player);
  }
  pollFamilies(t);
  reviewBudget(player, w.tick % day == 0);
}

void Community::countGoal(int player, TownGoal goal, int quantity) {
  auto &t = towns[player];
  auto &l = t.leader;
  if (!l.active() || l.current != goal || quantity <= 0)
    return;
  l.progress = std::min(l.target, l.progress + quantity);
  if (l.progress != l.target)
    return;
  ++l.completed;
  for (auto &f : t.families)
    changeTrust(f, f.civic.nextCall > w.tick ? 1 : 3);
  pollFamilies(t);
  reviewBudget(player, false);
  w.notify(player, "The town met its daily goal.", w.sides[player].capital);
}

int Community::influence(const Resident &r, const Object &u, Job job, int workplace) const {
  const auto &t = towns[u.owner];
  const auto &l = t.leader;
  if (!l.active() || !contributes(w, l.current, job, workplace))
    return 0;
  const auto &a = t.families[r.family].civic;
  if (a.duty)
    return 68;
  if (a.nextCall > w.tick && l.style == LeadershipStyle::Compel)
    return 0;
  if (l.style == LeadershipStyle::Reward || l.entrusted()) {
    const auto &s = w.sides[u.owner];
    const auto pay = t.shiftPay(r, job, s.stock[3], s.stock[0]);
    if (!pay.funded())
      return 0;
    const int extra = job == Job::Trade ? tradePremium(u.owner, r) : l.extraPay(s.stock[3] - pay.coins);
    if (extra)
      return 15 + 7 * extra;
    if (!l.entrusted())
      return 0;
  }
  if (l.style == LeadershipStyle::Compel)
    return 56;
  // A forester can make a better case for a logging shift. Experience
  // helps with the matching trade; it cannot overcome deep resentment.
  const auto *leader = t.find(l.resident);
  int expertise = leader ? leader->skills.level(job) : 0;
  return std::clamp((a.trust - 35) * 2 / 3 + 3 * expertise, -20, 36);
}

// Called only after the ordinary, fully funded job was available. Manual
// work, minors, time off, ineligible recruits and missing tools never lead
// to penalties. A single household cannot be fined every scheduling tick.
bool Community::callForWork(Resident &r, Object &u) {
  auto &t = towns[u.owner];
  auto &l = t.leader;
  if (!l.resident || r.choice != Job::Auto || !r.agreement.publicWork())
    return true;
  auto &f = t.families[r.family];
  auto &a = f.civic;
  auto &cash = w.sides[u.owner].stock[3];
  auto &shift = r.agreement;
  // A household owes one public shift, even if the project that led to
  // the refusal is complete. Concurrent relatives cannot clear it twice.
  if (a.duty) {
    bool other = std::ranges::any_of(
        t.adults, [&](const Resident &v) { return v.family == r.family && v.agreement.conscripted; });
    if (!other)
      shift.conscripted = true;
    return true;
  }
  if (!l.active() || !contributes(w, l.current, r.job, r.workplace))return true;
  const int extra = r.job == Job::Trade ? tradePremium(u.owner, r) : l.extraPay(cash);
  if (extra) {
    cash -= extra;
    t.heldCoins += extra;
    shift.premium = extra;
    t.log(w.tick, r, Entry::PostedPay, Resource::Gold, 0, extra);
  }
  if (l.style != LeadershipStyle::Compel || a.nextCall > w.tick || r.id == l.resident)
    return true;
  a.nextCall = w.tick + day;
  int willingness = std::clamp(36 + a.trust * 3 / 4 - 5 * f.hunger - 4 * f.cold, 10, 97);
  uint32_t vote = hash(w.config.seed + f.id * 521u + r.id * 23u + unsigned(w.tick / day) * 79u);
  changeTrust(f, -4);
  if (int(vote % 100) < willingness) {
    pollFamilies(t);
    return true;
  }
  r.offences=std::min(65535,r.offences+1);
  ++l.refusals;
  ++a.refusals;
  t.log(w.tick, r, Entry::CivicRefusal, Resource::Gold, 0);
  cancel(r, u);
  // A dissenter takes time for their own household. The normal
  // scheduler cannot simply reissue the same compulsory job next tick.
  r.freeUntil = w.tick + 8 * tickRate;
  if (l.penalty == Penalty::Fine) {
    int coins = std::min(2, f.spareCoins(familySize(t, r.family), t.foodPrice));
    if(coins<2){
      if(!r.debt)r.deadline=w.tick+day;
      r.debt+=2-coins;
      t.log(w.tick,r,Entry::Debt,Resource::Gold,0,2-coins);
    }
    if (coins) {
      f.coins -= coins;
      cash += coins;
      l.fines += coins;
      a.fines += coins;
      changeTrust(f, -7);
      t.log(w.tick, r, Entry::CivicFine, Resource::Gold, 0, coins);
    }
  } else if (l.penalty == Penalty::Duty) {
    a.duty = 1;
    changeTrust(f, -6);
    t.log(w.tick, r, Entry::CivicDuty, Resource::Gold, 1);
  }
  pollFamilies(t);
  return false;
}

void Community::releasePremium(Resident &r, Object &u, bool success) {
  auto &t = towns[u.owner];
  auto &l = t.leader;
  auto &a = r.agreement;
  auto &home = t.families[r.family];
  bool completed = success && u.alive();
  if (harvest(r.job) || r.job == Job::Build)
    completed = completed && a.progress > 0 &&
                (a.progress >= a.quota ||
                 (r.job == Job::Build && w.valid(r.workplace) && w.objects[r.workplace].complete() &&
                  w.objects[r.workplace].hp == w.objects[r.workplace].maxHp) ||
                 (harvest(r.job) && (!w.valid(r.workplace) || !w.objects[r.workplace].amount)));
  if (a.premium) {
    t.heldCoins -= a.premium;
    if (completed) {
      t.pay(r, a.premium);
      l.bonuses += a.premium;
      home.civic.rewards += a.premium;
      changeTrust(home, 2);
      pollFamilies(t);
      t.log(w.tick, r, Entry::CivicReward, a.good, 0, a.premium);
    } else {
      w.sides[u.owner].stock[3] += a.premium;
      t.log(w.tick, r, Entry::ReturnedPay, a.good, 0, a.premium);
    }
  }
  if (!completed)
    return;
  if (a.conscripted && home.civic.duty) {
    --home.civic.duty;
    ++home.civic.served;
    t.log(w.tick, r, Entry::CivicDuty, Resource::Gold, 0);
    pollFamilies(t);
  }
  if (r.job == Job::Smith || r.job == Job::Watch || r.job == Job::Archer)
    countGoal(u.owner, Defence, 1);
  if (r.job == Job::Trade && a.progress)
    countGoal(u.owner, Trade, 1);
  if (r.job == Job::Build)
    countGoal(u.owner, buildGoal(w, r.workplace), 1);
}
} // namespace battle::rts
