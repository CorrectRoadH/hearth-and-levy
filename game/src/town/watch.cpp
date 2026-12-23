#include "community.hpp"
#include "raiders.hpp"

namespace battle::rts {
using enum Kind;
bool sentrySite(Kind k) {
  return k == Town || k == Depot || k == Market || k == Farm || k == Pasture || k == Tower || k == Gate || k == Forge ||
         k == Barracks || k == Range || residence(k);
}
std::string_view name(Duty duty) {
  constexpr std::string_view names[]{"Available", "On patrol", "Responding", "Taking shelter",
                                     "Under orders", "On expedition"};
  return names[int(duty)];
}
WatchReport TownView::watchReport(const World &w, int player) const {
  WatchReport report;
  bool bot = w.config.slots[player].delegated();
  bool alarm = std::ranges::any_of(families, [](const Family &f) { return f.memory > 25; });
  int n = int(adults.size());
  int guardOrders = 0, bowOrders = 0;
  for (const auto &r : adults) {
    guardOrders += r.choice == Job::Watch;
    bowOrders += r.choice == Job::Archer;
    const auto &u = w.objects[r.id];
    if (u.kind == Kind::Guard || u.kind == Kind::Spear)
      ++report.guards.serving;
    if (u.kind == Kind::Bowman)
      ++report.archers.serving;
    if (r.agreement.training())
      ++(r.job == Job::Watch ? report.guards : report.archers).training;
    if (military(u.kind)) {
      report.payroll += 2 + bonus[int(r.job)];
      report.overdue += r.unpaidSince != 0;
    } else if (u.kind == Kind::Worker && !r.agreement.training() && jobAllowed(Job::Watch, w.personSeed(r.id)))
      ++report.eligible;
    report.patrols += r.post.duty == Duty::Patrol;
    report.responders += r.post.duty == Duty::Respond;
    report.field += r.post.duty == Duty::Field || r.post.duty == Duty::Expedition;
    report.sheltered += r.post.duty == Duty::Shelter && u.inside;
  }
  // Staff from the current population. Orders are minimums and volunteers
  // also take account of recent raids and extra pay offered by the council.
  report.guards.target =
      std::max({watch.guards, guardOrders,
                std::min(n / 3, (alarm ? 2 : 0) + bonus[int(Job::Watch)] + (bot ? 2 : 0))});
  report.archers.target = std::max(
      {watch.archers, bowOrders, bonus[int(Job::Archer)], (alarm || bot) ? std::max(1, n / 12) : 0});
  if (w.config.map == Map::Frontier) {
    report.guards.target = std::max(report.guards.target, n / 6);
    report.archers.target = std::max(report.archers.target, n / 12);
  }
  if (w.config.slots[player].raiders()) {
    report.guards.target = std::max(report.guards.target, raiders::guards(n));
    report.archers.target = std::max({watch.archers, bowOrders, bonus[int(Job::Archer)], raiders::archers(n)});
  }
  // A declared defence priority lasts for the full term, even if the
  // first weapons have already been delivered. Existing minimums stand.
  if (leader.defenceOrder()) {
    const int posts = (n + 2) / 3;
    report.guards.target = std::max(report.guards.target, posts - posts / 3);
    report.archers.target = std::max(report.archers.target, posts / 3);
  }
  if (war.mobilising()) {
    // Training still takes a home, an eligible adult, wages and a real weapon.
    report.guards.target = std::max(report.guards.target, std::min(n / 3, std::max(2, n / 5)));
    report.archers.target = std::max(report.archers.target, n / 9);
    const int strength = std::min(n * 2 / 5, (war.minimum * 4 + 2) / 3);
    report.guards.target = std::max(report.guards.target, strength - strength / 3);
    report.archers.target = std::max(report.archers.target, strength / 3);
  }
  return report;
}
bool TownView::emergencyDrill(const World &w, int player) const {
  // The hall can train one defender while the town is under attack. It
  // cannot staff a standing watch, support archery or replace a barracks.
  if (!watch.alert(w.tick) || w.count(player, Barracks))
    return false;
  const int hall = w.sides[player].base;
  if (!w.valid(hall) || !w.objects[hall].complete())
    return false;
  return std::ranges::none_of(adults, [&](const Resident &r) {
    return military(w.objects[r.id].kind) || r.agreement.training();
  });
}
std::string Community::watchPlan(int player, const Command &c) {
  auto &t = towns[player];
  if (!c.ids.empty() || c.value >= int(WatchRule::Count))
    return "Choose a watch order.";
  auto order = WatchRule(c.value);
  if (order == WatchRule::Protect) {
    if (c.target) {
      if (!w.valid(c.target))
        return "Choose a standing building.";
      auto &site = w.objects[c.target];
      if (site.owner != player || !site.complete() || !sentrySite(site.kind))
        return "Choose a completed site in your town.";
    }
    t.watch.focus = c.target;
    for (auto &r : t.adults)
      if (r.post.duty == Duty::Patrol)
        r.post.until = 0;
  } else {
    if (c.target + (order == WatchRule::Guards ? t.watch.archers : t.watch.guards) > w.config.limit)
      return "The watch cannot exceed the town limit.";
    (order == WatchRule::Guards ? t.watch.guards : t.watch.archers) = c.target;
  }
  prices(player, t, nextProject(player, t));
  return {};
}

// A computer town orders a standing watch just as a player can. It starts a
// few days before the first raid it plans and grows with the town.
void Community::keepWatch(int player, TownView &t) {
  const auto &slot = w.config.slots[player];
  if (!slot.bot() || w.config.map == Map::Frontier || w.tick % (day / 6))
    return;
  const auto plan = ambition(slot.seat);
  const int adults = int(t.adults.size());
  if (w.tick < (plan.raids - Ambition::drills) * day || adults < 10)
    return;
  const bool grown = plan.storms && w.tick >= (plan.storms - Ambition::drills) * day;
  t.watch.guards = std::max(2, adults / (grown ? plan.soldiers : plan.guards));
  t.watch.archers = t.watch.guards / 2;
}

// Guard work continues after training. Pay the household from the same
// finite treasury as other shifts. Shared duty can cover a shortfall in food.
void Community::payWatch(TownView &t, Resident &r, Object &u) {
  if (!r.nextPay || w.tick < r.nextPay)
    return;
  auto &side = w.sides[u.owner];
  auto &family = t.families[r.family];
  const int pay = 2 + t.bonus[int(r.job)];
  // A council that saves for a ram feeds its soldiers instead, if it can.
  const bool saving = t.charter != Charter::Wages && side.stock[0] > side.population / 2 && savesForRam(u.owner, t);
  if (side.stock[3] >= pay && !saving) {
    side.stock[3] -= pay;
    t.pay(r,pay);
    t.log(w.tick, r, Entry::Wages, Resource::Gold, 0, pay);
  } else if (t.charter != Charter::Wages && side.stock[0] > 0) {
    --side.stock[0];
    ++family.pantry;
    t.log(w.tick, r, Entry::Rations, Resource::Food, 1);
  } else {
    // No back pay is invented. Try again when the next cart arrives.
    if (!r.unpaidSince)
      r.unpaidSince = w.tick;
    r.nextPay = w.tick + 5 * tickRate;
    return;
  }
  r.unpaidSince = 0;
  r.nextPay = w.tick + day / 4;
}

void Community::takePost(Object& u,const Object& b,Point centre,int stop){
  // Walk a circuit in a stable direction, with different offsets per sentry.
  // Archers hold the rear approaches longer. Do not stand in the doorway.
  const Point out=b.p-centre;
  const float outward=out.sq()>.1f?steady::atan2(out.x,out.z):(centre.x<0?pi/2:-pi/2);
  const auto seed=hash(u.id*71u+b.id);
  const float direction=seed%2?1.f:-1.f;
  const float start=outward+(u.kind==Bowman?pi:0)+(random(seed)-.5f)*1.31f;
  const float radius=b.radius()+1.64f+random(seed+1)*.88f;
  Point destination=u.p;
  float best=1e9f;
  for(int n=0;n<20;++n){
    float angle=start+direction*(stop*1.256637f+(n%2?1.f:-1.f)*((n+1)/2)*.314159f);
    Point at=b.p+Point{steady::sin(angle),steady::cos(angle)}*radius;
    if(!w.nav.clear(at)||w.nav.separated(u.p,at))continue;
    if(std::abs(wrap(angle-b.angle))<.24f&&residence(b.kind))continue;
    const float score=float(n)+(distance(at,u.p)<2.6f?30:0)+(w.nav.straight(u.p,at)?0:4);
    if(score<best){destination=at;best=score;}
    if(best<=n)break;
  }
  w.issue(u,{Task::Patrol,0,destination});
  u.order.sentry=true;
  u.anchor=destination+(destination-b.p).unit()*7.f;
  u.watchStep=stop;
}
void Community::patrol(TownView &t, Resident &r, Object &u) {
  if (u.enemy || u.inside)
    return;
  auto centre = w.sides[u.owner].capital;
  if (r.post.duty == Duty::Patrol && w.valid(r.post.site) && w.tick < r.post.until &&
      u.order.task == Task::Patrol && u.order.sentry){
    if(u.watchUntil&&w.tick>=u.watchUntil)
      takePost(u,w.objects[r.post.site],centre,u.watchStep+1);
    return;
  }
  int best = 0;
  float value = -1e6f;
  for (int id : w.structures) {
    auto &b = w.objects[id];
    if (!b.alive() || b.owner != u.owner || !b.complete() || !sentrySite(b.kind))
      continue;
    // Avoid stacking the whole watch at one worksite. A player may give
    // one site priority without micromanaging individual sentries.
    int colleagues = 0, workers = 0;
    for (auto &other : t.adults) {
      if (other.id == r.id)
        continue;
      if (other.post.duty == Duty::Patrol && other.post.site == id)
        ++colleagues;
      if (other.workplace && w.valid(other.workplace) && distance(w.objects[other.workplace].p, b.p) < 8.f)
        ++workers;
    }
    float rank = (b.kind == Gate      ? 34.f
                  : b.kind == Depot     ? 29.f
                  : b.kind == Farm    ? 24.f
                  : b.kind == Market  ? 21.f
                  : b.kind == Pasture ? 18.f
                  : b.kind == Tower   ? 16.f
                  : b.kind == Town    ? 14.f
                                      : 7.f);
    rank += std::min(12.f, distance(centre, b.p) * .48f) + std::min(3, workers) * 5;
    rank += (id == t.watch.focus ? 64 : 0) + (w.tick - b.hurt < day && b.hurt >= 0 ? 22 : 0);
    rank -= colleagues * 32;
    if (id == r.post.site && r.post.until <= w.tick)
      rank -= 12;
    if (rank > value) {
      value = rank;
      best = id;
    }
  }
  if (!best)
    return;
  takePost(u,w.objects[best],centre,0);
  r.post = {Duty::Patrol, best, w.tick + tickRate * (38 + int(hash(u.id) % 14))};
}

void Community::shelter(TownView &t, Resident &r, Object &u, const Object *danger) {
  bool fleeing = r.post.duty == Duty::Shelter;
  if (!danger) {
    if (!fleeing)
      return;
    if (r.post.until <= w.tick || !w.valid(r.post.site)) {
      r.post = {};
      if (u.inside == t.families[r.family].house && u.inside && (hour(w.tick) < 6 || hour(w.tick) >= 21) &&
          !u.load && !r.visit.active())
        return;
      leave(u);
      w.issue(u, {});
      if (u.load && r.agreement.active()) {
        // An outbound cart still holds the buyer's coins or seller's
        // shipment. Resume only if both ends of that trade are intact.
        if (r.job == Job::Trade && r.agreement.stage != Delivery::Returning && w.valid(r.workplace) &&
            w.valid(u.home) && w.tick < r.agreement.due)
          w.issue(u, {Task::Trade, r.workplace, w.objects[r.workplace].p});
        else
          returnLoad(r, u);
      }
      return;
    }
  } else if (fleeing)
    r.post.until = w.tick + tickRate * 6;
  if (fleeing && u.inside)
    return;
  if (!fleeing) {
    if (u.inside || !danger)
      return;
    // Close interrupted work on its original terms. Keep already gathered
    // loads with the carrier, including the original owner and destination.
    if (r.agreement.active() && !(r.job == Job::Trade && u.load))
      cancel(r, u);
    r.visit.insideSince = -1;
    r.post = {Duty::Shelter, 0, w.tick + tickRate * 6};
  }
  if (w.valid(r.post.site) && u.order.task == Task::Garrison && u.order.target == r.post.site)
    return;
  int home = t.families[r.family].house;
  float score = 1e6f;
  int best = 0;
  for (int id : w.structures) {
    auto &b = w.objects[id];
    if (!b.alive() || !b.complete() || b.owner != u.owner)
      continue;
    int places = id == home ? householdSize(b.kind) : garrisonLimit(b.kind);
    if (!places || int(b.sheltered.size()) >= places || w.nav.separated(u.p, b.p))
      continue;
    float cost = distance(u.p, b.p);
    if (danger) {
      float separation = distance(b.p, danger->p);
      if (separation < 6)
        cost += 12;
      if (dot((b.p - u.p).unit(), (danger->p - u.p).unit()) > .68f)
        cost += 9;
    }
    if (cost < score) {
      score = cost;
      best = id;
    }
  }
  if (best) {
    r.post.site = best;
    w.issue(u, {Task::Garrison, best, w.objects[best].p});
    u.urgent=true;
  } else if (danger && u.order.task != Task::Move) {
    auto target = clampToMap(u.p + (u.p - danger->p).unit() * 9.f, 2);
    w.issue(u, {Task::Move, 0, target});
    u.urgent=true;
  }
}

namespace {
// A wounded watch member needs an actual garrison bed. Include people
// already walking there so a whole squad won't compete for the last one.
int recoverySite(const World &w, const TownView &t, const Object &u) {
  float nearest = 1e9f;
  int best = 0;
  for (int id : w.structures) {
    const auto &site = w.objects[id];
    if (site.owner != u.owner || !site.alive() || !site.complete())
      continue;
    int free = garrisonLimit(site.kind) - int(site.sheltered.size());
    float d = (u.p - site.p).sq();
    if (free <= 0 || d >= nearest || w.nav.separated(u.p, site.p))
      continue;
    for (const auto &resident : t.adults) {
      const auto &other = w.objects[resident.id];
      if (other.active() && other.order.task == Task::Garrison && other.order.target == id) {
        if (!--free)
          break;
      }
    }
    if (free > 0) {
      best = id;
      nearest = d;
    }
  }
  return best;
}
} // namespace

void Community::retaliate(Object& u,const Object& attacker){
  if(u.controlled()||u.levy||u.enemy||u.load||u.inside||u.afloat||u.urgent||u.doorway||
     !u.pending.empty()||(u.order.task!=Task::Idle&&u.order.task!=Task::Move)||
     u.order.passage>=0||u.order.raid||u.order.sentry||!attacker.active()||
     !mobile(attacker.kind)||attacker.kind==Ram||!w.enemy(u.owner,attacker.owner)||
     !w.visible(u.owner,attacker)||w.safeConduct(u.owner,attacker)||
     distance(u.p,attacker.p)>w.range(u)+attacker.radius()||w.wallCover(u.p,attacker.p))return;
  auto* r=towns[u.owner].find(u.id);
  if(!r||r->directed||r->equipping||r->manualUntil>w.tick||r->choice!=Job::Auto||
     r->agreement.active()||r->post.duty!=Duty::None||r->visit.active()||r->trip.active()||
     r->fitting||r->job!=Job::Auto)return;
  // An unoccupied walker may defend themself without enlisting. Preserve
  // the original walk and let the next order cancel this response normally.
  const auto previous=u.order;
  w.issue(u,{Task::Guard,attacker.id,u.p});
  u.order.response=true;
  u.enemy=attacker.id;
  if(previous.task==Task::Move)u.pending.push_back(previous);
}

void Community::watch(int player, TownView &t) {
  auto &watch = t.watch;
  auto &side = w.sides[player];
  if (watch.focus && !w.valid(watch.focus))
    watch.focus = 0;
  if (w.tick % 5 && side.warning != w.tick)
    return;
  // The watch shares its town's sight. A raider behind the fog is never
  // tracked by ID. The last observation is all that a responder may use.
  struct Threat { const Object* actor; int assigned=0; };
  std::vector<Threat> threats;
  float nearest = 1e9f;
  for (int id : w.actors) {
    const auto &e = w.objects[id];
    if (!e.active() || !w.enemy(player, e.owner) || !e.armedThreat() || e.order.sentry ||
        w.safeConduct(player,e) || !w.visible(player, e) ||
        !w.nearTown(player, e.p))
      continue;
    threats.push_back({&e});
    float d = (e.p - side.capital).sq();
    if (d < nearest) {
      watch.lastSeen = e.p;
      nearest = d;
    }
  }
  watch.hostiles = int(threats.size());
  if (watch.hostiles)
    watch.contact = w.tick;
  else if (side.warning == w.tick && w.nearTown(player, side.alarm)) {
    watch.lastSeen = side.alarm;
    watch.contact = w.tick;
  }
  // The people behind a rampart can hear it come under fire even when
  // the archer is beyond their sight. Clear that approach, leaving the
  // rest of town free to work. Use only the town's own damaged sites.
  const Object *breach = nullptr;
  if (watch.alert(w.tick) && side.warning >= 0)
    for (int id : w.structures) {
      const auto &b = w.objects[id];
      if (b.owner == player && (fortification(b.kind) || b.kind == Tower) && b.hurt >= 0 &&
          w.tick - b.hurt < 8 * tickRate && (!breach || b.hurt > breach->hurt))
        breach = &b;
    }
  for (auto &r : t.adults) {
    auto &u = w.objects[r.id];
    const bool soldier = military(u.kind);
    if (soldier)
      payWatch(t, r, u);
    // The crew rows home on the alarm. A shelter order out on the river
    // would cancel the live contract before the fish reach the landing.
    if (r.id==t.hero.resident || u.controlled() || u.afloat || u.countering() || r.manualUntil > w.tick || r.post.duty == Duty::Field ||
        r.post.duty == Duty::Expedition)
      continue;
    if (soldier && r.post.duty == Duty::Shelter) {
      // Only release an automatic posting. A manual garrison stays under
      // the player's control even once the occupant has fully recovered.
      if (u.inside && u.inside == r.post.site) {
        if (u.hp < u.maxHp && (u.hp * 2 < u.maxHp || !watch.alert(w.tick)))
          continue;
        leave(u);
      } else if (u.order.task == Task::Garrison && u.order.target == r.post.site &&
                 w.valid(r.post.site) && w.tick < r.post.until && !watch.alert(w.tick) &&
                 !w.nav.separated(u.p, w.objects[r.post.site].p))
        continue;
      r.post = {};
    }
    if (soldier && (u.inside || r.visit.active() || r.agreement.active()))
      continue;
    if (soldier && u.hp * 2 < u.maxHp && !u.enemy && !watch.alert(w.tick) && !r.fitting &&
        u.order.passage < 0 && !r.manualUntil && (u.id + w.tick / 5) % (tickRate / 5) == 0) {
      if (int site = recoverySite(w, t, u)) {
        r.post = {Duty::Shelter, site, w.tick + day / 2};
        w.issue(u, {Task::Garrison, site, w.objects[site].p});
        continue;
      }
    }
    // A sentry protects the district. It must not chase a withdrawing scout
    // back to its keep and take the whole watch on an unauthorised offensive.
    if(soldier && threats.empty()){
      bool pullingBack = r.post.duty==Duty::Respond && r.post.site==side.base &&
                         u.order.task==Task::Move && w.tick<r.post.until;
      if(pullingBack)continue;
      bool pursued=w.valid(u.enemy)&&w.visible(player,w.objects[u.enemy])&&
        !w.nearTown(player,w.objects[u.enemy].p);
      if(pursued||!w.nearTown(player,u.p)){
        auto goal=side.capital+(u.p-side.capital).unit()*12.f;
        w.issue(u,{Task::Move,0,goal});
        r.post={Duty::Respond,side.base,w.tick+tickRate*12};
        continue;
      }
    }
    const Object *threat = nullptr;
    Threat* assignment=nullptr;
    float best = 1e6f;
    for (auto &candidate : threats) {
      const auto *hostile=candidate.actor;
      float d = distance(u.p, hostile->p);
      if (!soldier && hostile->enemy != u.id && d > std::max(8.f, w.range(*hostile) + 1.5f))
        continue;
      if(soldier){
        // Finish the current swing. Between strikes, answer the sword
        // already in reach before chasing an archer beyond the gate.
        const bool close = u.kind != Bowman && d <= w.range(u) + hostile->radius() + .45f &&
                           !w.wallCover(u.p, hostile->p);
        if (close)
          d -= 16.f + (hostile->enemy == u.id ? 4.f : 0.f);
        else if (hostile->bow())
          d -= 3.f;
        d += std::min(6, candidate.assigned) * 1.7f;
        if (u.enemy == hostile->id)
          d -= (u.swing >= 0 || u.kind == Bowman) ? 1000.f : 3.f;
      }
      if (d < best) {
        best = d;
        assignment=&candidate;
        threat = hostile;
      }
    }
    if (!soldier) {
      // A survey has its own escape route and must hand in its observations
      // at home. Replacing that journey with a shelter job loses the report.
      if (scouts[player].assigned(r.id, r.agreement.ticket))
        continue;
      if (!threat && breach && !r.agreement.training() && distance(u.p, breach->p) < 16.f)
        threat = breach;
      // A hit in poor visibility still prompts flight. The civilian knows
      // where they were hit, without knowing who fired or where they stood.
      if (!threat && u.hurt >= 0 && w.tick - u.hurt < 5)
        shelter(t, r, u, &u);
      else if (threat || r.post.duty == Duty::Shelter)
        shelter(t, r, u, threat);
      continue;
    }
    if (threat) {
      ++assignment->assigned;
      if (u.swing < 0 && u.enemy != threat->id &&
          (u.order.task != Task::Attack || u.order.target != threat->id)) {
        w.issue(u, {Task::Attack, threat->id, threat->p});
        u.order.response = true;
      }
      r.post = {Duty::Respond, 0, w.tick + tickRate * 12};
      // A newly drilled volunteer facing a live raid takes the first
      // watch wage home in advance. Keep the original payroll dates.
      // The next due date moves past the first period, so changing
      // targets cannot pay the same shift again.
      if (u.kind == Guard && r.choice == Job::Auto && r.since > 0 && !r.unpaidSince &&
          r.nextPay == r.since + day / 4 && !w.count(player, Barracks)) {
        const int due = r.nextPay;
        r.nextPay = w.tick;
        payWatch(t, r, u);
        if (!r.unpaidSince)
          r.nextPay = due + day / 4;
      }
    } else if (watch.alert(w.tick)) {
      if (!u.enemy && r.post.duty != Duty::Respond) {
        w.issue(u, {Task::AttackMove, 0, watch.lastSeen});
        u.order.sentry = true;
      }
      r.post = {Duty::Respond, 0, watch.contact + tickRate * 12};
    } else
      patrol(t, r, u);
  }
}
} // namespace battle::rts
