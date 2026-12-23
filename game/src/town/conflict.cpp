#include "community.hpp"
#include "raiders.hpp"

namespace battle::rts {
namespace {
using enum WarStage;
bool accepts(Kind site, Resource g) {
  return store(site) || (site == Kind::Market && (g == Resource::Food || g == Resource::Wood));
}
bool canServe(const Resident &r, const Object &u, bool starving) {
  return military(u.kind) && u.active() && !u.controlled() && !u.enemy && !u.load && u.hp * 2 >= u.maxHp &&
         (!r.unpaidSince||(starving&&!r.marchOwed)) && !r.visit.active() && !r.agreement.active() && !r.fitting && !r.manualUntil &&
         (r.post.duty == Duty::Patrol || r.post.duty == Duty::None);
}
// Families may offer their own arms for a food expedition. A volunteer
// cannot abandon a contract, act under two commanders, or pledge a loan.
// The home watch keeps its reserve. At most one in three adults can leave
// as civilians and at most one person from any household goes at a time.
Resource offeredWeapon(const World& w,const Resident& r){
  if(r.equipped.ownsWeapon())return r.equipped.pieces.weapon==Resource::Pebble?Resource::Count:r.equipped.pieces.weapon;
  for(auto g:{Resource::Bow,Resource::WarSpear,Resource::Sword,Resource::Stick})
    if(r.possessions[g]&&canEquip(people::bodyFor(w.personSeed(r.id)),g))return g;
  return Resource::Count;
}
void foodVolunteers(const World& w,int player,TownView& t,std::vector<int>& available){
  auto& c=t.war;
  if(!t.famine()||c.reason!=Resource::Food||c.stage!=WarStage::Petition||
     c.minimum>WarCouncil::minimumForce||c.ready-c.reserve>=c.minimum)return;
  const auto limit=std::min(int(t.adults.size()/3),c.minimum-(c.ready-c.reserve));
  if(!limit)return;
  std::vector<bool> pledged(t.families.size());
  int count=0;
  for(auto& r:t.adults){
    const auto& f=t.families[r.family];
    const auto& u=w.objects[r.id];
    if(pledged[r.family]||f.grievance[warIndex(Resource::Food)]<warSupport||
       f.hunger<2||f.pantry||u.kind!=Kind::Worker||!u.active()||u.controlled()||u.levy||u.load||u.enemy||
       u.hp*4<u.maxHp*3||r.manualUntil||r.choice!=Job::Auto||r.freeUntil>w.tick||
       r.directed||r.equipping||r.post.duty!=Duty::None||r.equipped.borrowed||r.marchOwed||
       r.fitting||r.trip.active()||r.agreement.active()||r.visit.active()||t.committed(r)||
       r.id==t.leader.resident||r.id==t.market.office.resident||
       !w.nearTown(player,u.p)||offeredWeapon(w,r)==Resource::Count)continue;
    pledged[r.family]=true;
    // Put civilians ahead of the reserved watch, never in its place.
    available.insert(available.end()-c.reserve,r.id);
    ++c.ready;
    if(++count==limit)break;
  }
}
void change(WarCouncil &c, WarStage stage, int tick, int duration = 0) {
  c.stage = stage;
  c.since = tick;
  c.until = duration ? tick + duration : 0;
  c.block = WarBlock::None;
}
void clearMotion(WarCouncil &c) {
  c.approved = false;
  c.pledged = 0;
  c.reason = Resource::Count;
  c.rival = -1;
  c.observed = -1;
  c.minimum = WarCouncil::minimumForce;
  c.site = Kind::Count;
  c.objective = {};
  c.serial = c.sent = c.away = c.carried = c.delivered = 0;
  c.outcome = WarOutcome::None;
}
} // namespace

std::string Community::warOrder(int player, const Command &cmd) {
  auto &c = towns[player].war;
  if (!cmd.ids.empty() || cmd.value >= int(WarOrder::Count) || cmd.p != Point{} || cmd.rate)
    return "Choose a war council order.";
  auto action = WarOrder(cmd.value);
  if (action == WarOrder::Settle)
    return settleTerms(player, cmd.target, cmd.serial);
  if (cmd.target)
    return "Choose a war council order.";
  if (action == WarOrder::Approve || action == WarOrder::Recall) {
    if (!c.serial || cmd.serial != c.serial)
      return "That petition has changed.";
    if (action == WarOrder::Approve) {
      if (towns[player].watch.alert(w.tick) || c.threatened())
        return "Defend the town before sending the watch away.";
      if (c.policy != WarPolicy::Consult || c.stage != Petition || c.approved)
        return "No petition awaits approval.";
      c.approved = true;
    } else {
      if (!(c.stage == Scout || c.declared() || (c.stage == Petition && c.approved)))
        return "No expedition to recall.";
      recall(player, WarOutcome::Recalled);
    }
    return {};
  }
  if (cmd.serial)
    return "Choose a standing order.";
  c.policy = action == WarOrder::Defend     ? WarPolicy::Defend
             : action == WarOrder::Delegate ? WarPolicy::Delegate
                                            : WarPolicy::Consult;
  if (c.stage == Petition)
    c.approved = false;
  if (c.policy == WarPolicy::Defend && (c.stage == Scout || c.declared()))
    recall(player, WarOutcome::Recalled);
  return {};
}

int Community::visibleForces(int observer, int defendingTeam, Point centre, float radius) const {
  int total = 0;
  w.space.around(centre, radius, [&](int id) {
    const auto &actor = w.objects[id];
    if (actor.active() && actor.armedThreat() && w.enemy(observer, actor.owner) &&
        (defendingTeam < 0 || w.allied(defendingTeam, actor.owner)) && w.visible(observer, actor) &&
        (actor.p - centre).sq() <= radius * radius)
      ++total;
  });
  return total;
}

// Observe a store only while the building is visible. Last sightings are
// observations of places, never handles into an unseen town's current ledger.
void Community::observeStores(int player) {
  auto &sites = reports[player].stores;
  // A computer town with designs on its neighbours does not forget where their halls stand.
  const bool keen = w.config.slots[player].bot() && w.config.map != Map::Frontier;
  std::erase_if(sites, [&](const Report &s) {
    return (w.tick - s.seen >= 2 * day && !(keen && s.kind == Kind::Town)) || w.sight[player].at(s.p) == 2 ||
           !w.enemy(player, s.owner);
  });
  for (int id : w.structures) {
    const auto &b = w.objects[id];
    if ((!store(b.kind) && b.kind != Kind::Market) || !w.enemy(player, b.owner) || !w.visible(player, b) ||
        !b.alive() || !b.complete())
      continue;
    const int defenders = visibleForces(player, b.owner, b.p, 16.f);
    sites.push_back({b.p, b.kind, b.owner, w.tick, defenders});
  }
}

void Community::campaign(int player, TownView &t) {
  auto &c = t.war;
  auto &side = w.sides[player];
  const bool raid = w.config.slots[player].raiders();
  auto &intel = reports[player];
  observeStores(player);
  if (c.threatened() && w.config.slots[player].delegated())
    considerTerms(player);
  const bool famine=t.famine();
  std::vector<int> available, party;
  bool overdue = false;
  for (const auto &r : t.adults) {
    const auto &u = w.objects[r.id];
    if (r.post.duty == Duty::Expedition) {
      party.push_back(r.id);
      // Late pay ends a march for supplies. Nobody turns back in sight of plunder.
      overdue |= r.unpaidSince != 0 && c.reason != Resource::Food && !intel.storming && intel.coveted < 0;
    } else if (canServe(r, u, famine) && w.nearTown(player, u.p))
      available.push_back(r.id);
  }
  c.ready = int(available.size());
  // A depleted watch keeps a minimum garrison even when only a handful
  // of adults remain fit for service. Player-issued field orders still work.
  const int garrison = std::max(1, int(t.adults.size()) / 14);
  c.reserve = std::min(c.ready, std::max(garrison, (c.ready + 3) / 4));
  c.away = int(party.size());
  if (c.stage == Collect) {
    collectTerms(player, party);
    return;
  }
  if (c.stage == Return) {
    bringHome(player);
    return;
  }
  if (c.stage == Recover) {
    if (w.tick < c.until)
      return;
    // Rest after a march. A plan dropped on the way is soon taken up again.
    const int pause = c.sent > 1 ? ambition(w.config.slots[player].seat).pause : 1;
    clearMotion(c);
    change(c, Peace, w.tick);
    intel.restUntil = w.tick + pause * day;
    intel.storming = false;
  }
  const int families = int(t.families.size());
  bool alarm = t.watch.alert(w.tick) || c.threatened();
  if (w.config.slots[player].bot() && ramOf(player) && !c.declared() && w.tick - intel.ramSince > Ambition::patience * day)
    retireRam(player);
  if (c.active()) {
    if (alarm) {
      recall(player, WarOutcome::Alarm);
      return;
    }
    if (overdue || party.empty() || (!breaking(player) && (intel.storming ? 3 : 2) * c.away <= c.sent)) {
      recall(player, WarOutcome::Losses);
      return;
    }
    if (!intel.storming && !c.cause()->shortage()) {
      if (!intel.quietSince)
        intel.quietSince = w.tick;
      if (w.tick - intel.quietSince >= tickRate * 4) {
        recall(player, WarOutcome::Relieved);
        return;
      }
    } else
      intel.quietSince = 0;
    if (c.declared() && (!w.enemy(player, c.rival) || w.sides[c.rival].defeated >= 0)) {
      recall(player, WarOutcome::Empty);
      return;
    }
    if (c.stage == Muster) {
      if (w.tick < c.until)
        return;
      change(c, March, w.tick, intel.storming ? 2 * day : day);
      w.apply(player, {Verb::AttackMove, 0, 0, c.objective, party});
      for (int id : party)
        w.objects[id].order.raid = true;
      return;
    }
    if (c.stage == March) {
      // Approaching the town often reveals reinforcements hidden from the
      // scout. Use only contacts visible now, never the opposing payroll.
      c.observed = std::max(c.observed, visibleForces(player, c.rival, c.objective, 28.f));
      if (4 * c.observed > 5 * c.sent && !intel.holdingSince)
        recall(player, WarOutcome::Outnumbered);
      else if (w.tick >= c.until)
        recall(player, WarOutcome::Timeout);
      else if (intel.storming) {
        if (!escortRam(player, party))
          stormHall(player, party);
      }
      else if (!intel.quietSince)
        takeStores(player, party);
      return;
    }
  }

  // Keep a petition on one good. A previous authorisation must never carry
  // over to another shortage, even if both get a majority in the same vote.
  if (c.stage != Scout) {
    // Several unfilled building orders can predate the first missed meal.
    // A majority of households going hungry for two mealtimes may replace
    // an earlier petition. The new cause needs fresh consent.
    if (c.stage != Petition || !c.cause()->majority(families) || (famine&&c.reason!=Resource::Food)) {
      int best = -1;
      for (int i = 0; i < int(c.demand.size()); i++) {
        auto &d = c.demand[i];
        if ((famine&&warGoods[i]!=Resource::Food)||!d.shortage() || !d.pressure)
          continue;
        auto score = [](const WarDemand &need) { return 101 * need.support + need.pressure; };
        if (best < 0 || score(d) > score(c.demand[best]))
          best = i;
      }
      auto reason = best < 0 ? Resource::Count : warGoods[best];
      auto stage = best < 0 ? Peace : c.demand[best].majority(families) ? Petition : Shortage;
      if (reason != c.reason || stage != c.stage) {
        clearMotion(c);
        c.reason = reason;
        change(c, stage, w.tick);
        intel.tradeSince = intel.quietSince = 0;
        if (stage == Petition) {
          c.serial = w.tick;
          w.notify(player, "Households demand action over " + std::string(name(reason)) + ".",
                   side.capital);
        }
      }
    }
    if (c.stage != Petition)
      return;
  }
  // An empty public store is evidence about this good, not about every
  // town. A fresh offer in the same good is a reason to reconsider sooner.
  const int item = warIndex(c.reason);
  for (int owner = 0; owner < players; ++owner) {
    auto &empty = intel.depleted[owner][item];
    const auto &lot = t.market.listings[owner];
    if (lot.good == c.reason && lot.serial && lot.serial != empty.listing)
      empty = {};
  }
  const Report *target = nullptr;
  float bestScore = -1e6f;
  for (const auto &s : intel.stores) {
    if (!accepts(s.kind, c.reason) || w.sides[s.owner].defeated >= 0 ||
        intel.depleted[s.owner][item].until > w.tick || intel.truceUntil[s.owner] > w.tick)
      continue;
    // A storehouse on the near frontier is preferable to the defended hall.
    // An observed market handling this particular good is a stronger lead.
    const auto &listing = t.market.listings[s.owner];
    bool quote = s.kind == Kind::Market && listing.serial && listing.good == c.reason;
    float score = (s.kind == Kind::Town ? 0.f : 32.f) + (quote ? 18.f : 0.f) - distance(s.p, side.capital) -
                  float(w.tick - s.seen) / day * 15.f - 3.f * s.defenders;
    if (raid)
      score += raiders::preference(s.kind, s.defenders);
    if (s.owner == intel.lostRival && w.tick < intel.lostUntil)
      score -= 20.f;
    if (score > bestScore) {
      target = &s;
      bestScore = score;
    }
  }
  // The town itself comes first for a council that is strong enough: half as
  // many soldiers again as were seen there, with a ram or in great numbers.
  int storming = 0;
  if (const auto *hall = c.stage == Scout || alarm ? nullptr : assault(player, t)) {
    const auto plan = ambition(w.config.slots[player].seat);
    int ram = ramOf(player), spare = c.ready - c.reserve;
    if (!ram && spare >= plan.escort && orderRam(player, available)) {
      ram = ramOf(player);
      c.ready = int(available.size());
      spare = c.ready - c.reserve;
    }
    const bool built = w.valid(ram) && w.objects[ram].kind == Kind::Ram;
    if (ram && !built) {
      c.block = WarBlock::Troops;
      return;
    }
    const int needed = std::max(plan.escort + (built ? 0 : Ambition::unaided), (3 * hall->defenders + 1) / 2);
    if (spare >= needed) {
      target = hall;
      storming = needed;
    } else if (w.tick < std::max(intel.restUntil, plan.storms * day) + Ambition::patience * day) {
      // Better to wait for the ram and the last recruits than to waste the soldiers on a raid.
      c.block = built ? WarBlock::Troops : WarBlock::Funds;
      return;
    }
  }
  intel.storming = storming > 0;
  const int previous = c.rival;
  c.rival = target ? target->owner : -1;
  c.site = target ? target->kind : Kind::Count;
  c.observed = target ? target->defenders : -1;
  // An estimate from a sighting is a floor, never a peek at today's roster.
  c.minimum = std::max(WarCouncil::minimumForce, (4 * c.observed + 4) / 5);
  if (intel.coveted == item)
    c.minimum = std::max({c.minimum, ambition(w.config.slots[player].seat).band, storming});
  if (target && intel.lostRival == c.rival && w.tick < intel.lostUntil)
    c.minimum = std::max(c.minimum, intel.regroup);
  c.minimum = std::min(c.minimum, w.config.limit);
  c.objective = target ? target->p : Point{};
  if (c.stage == Scout) {
    auto &scout = w.objects[party.front()];
    auto &r = *t.find(scout.id);
    if (!r.post.site) {
      // A watch on the far side of the road is useful intelligence. Turn
      // away when a patrol can close in a couple of strides or the scout
      // has taken a serious hit, even if the store is still out of sight.
      const int hourNow = hour(w.tick);
      const bool dark = hourNow >= 21 || hourNow < 6;
      const bool unsafe = (scout.hurt >= c.since && scout.hp * 4 < scout.maxHp * 3) ||
                          visibleForces(player, -1, scout.p, dark ? 9.f : 3.5f) ||
                          visibleForces(player, -1, scout.p, 8.f) >= 3;
      if (!target && !unsafe && w.tick < c.until && scout.order.task == Task::Move)
        return;
      // Returning under a move order keeps reconnaissance separate from
      // fighting. A patrol order out here could start an unapproved attack.
      r.post.site = side.base;
      w.issue(scout, {Task::Move, side.base, side.capital, true});
      c.until = w.tick + std::max(day / 2, int(tickRate * (8 + distance(scout.p,side.capital)/2.55f)));
      return;
    }
    if (distance(scout.p, side.capital) > 12.f && w.tick < c.until)
      return;
    finishExpedition(t,r,scout);
    w.issue(scout, {});
    intel.nextScout = w.tick + tickRate * 30;
    change(c, Petition, w.tick);
    c.sent = c.away = 0;
    c.serial = w.tick;
    c.approved = false;
    if (!c.cause()->majority(families)) {
      recall(player, WarOutcome::Relieved);
      return;
    }
  } else if (previous != c.rival) {
    // A scout mandate is not permission to attack a newly identified town.
    c.serial = w.tick;
    c.approved = false;
  }
  c.block = WarBlock::None;
  if (c.policy == WarPolicy::Defend) {
    c.block = WarBlock::DefenceOnly;
    return;
  }
  if (alarm) {
    c.block = WarBlock::HomeThreat;
    return;
  }
  if (c.policy == WarPolicy::Consult && !c.approved) {
    c.block = WarBlock::Consent;
    return;
  }
  // Give a funded relief shipment time to finish before breaking the route.
  const bool greedy = intel.coveted == item;
  bool enRoute = !greedy && std::ranges::any_of(t.adults, [&](const Resident &r) {
    const auto &a = r.agreement;
    return r.job == Job::Trade && a.active() && a.good == c.reason &&
           (a.stage == Delivery::Import ||
            (a.stage == Delivery::Returning && w.objects[r.id].cargo == c.reason));
  });
  if (enRoute && w.tick - c.serial < day / 2) {
    c.block = WarBlock::Trade;
    return;
  }
  auto order = greedy ? TradeRequest{} : t.market.request.quantity ? t.market.request : relief(player, t);
  if (order.buy && order.good == c.reason && order.quantity) {
    if (!intel.tradeSince)
      intel.tradeSince = w.tick;
    if (w.tick - intel.tradeSince < day / 4) {
      c.block = WarBlock::Trade;
      return;
    }
  }
  if(famine)foodVolunteers(w,player,t,available);
  if (!w.valid(side.base) || !w.objects[side.base].complete() || c.ready <= c.reserve) {
    c.block = WarBlock::Troops;
    return;
  }
  if (!target) {
    if (intel.nextScout > w.tick) {
      c.block = WarBlock::NoTarget;
      return;
    }
    const auto regions = w.config.startingRegions();
    Point goal{};
    bool found = false;
    for (int n = 0; n < w.config.count(); n++) {
      Point region = regions[(intel.route++) % w.config.count()];
      if (distance(region, side.capital) < 24 || w.sight[player].at(region) == 2)
        continue;
      // Route around the location we actually inspected. The starting
      // regions themselves reveal neither settlement identity nor stock.
      if (std::ranges::any_of(intel.depleted, [&](const auto &goods) {
            const auto &empty = goods[item];
            return empty.until > w.tick && distance(region, empty.last) < 29.f;
          }))
        continue;
      // If the road was screened, observe the same public starting region
      // from alternate flanks on later circuits. No hidden building IDs.
      constexpr std::array offsets{0.f, -12.f, 12.f};
      auto pass = (intel.route - 1) / w.config.count();
      auto direction = (side.capital - region).unit();
      goal = region + direction * 6.f + right(direction) * offsets[pass % offsets.size()];
      found = true;
      break;
    }
    if (!found) {
      c.block = WarBlock::NoTarget;
      return;
    }
    // Bowmen see farther. Prefer an uninjured volunteer who can reach
    // the frontier without bringing the whole watch along as an escort.
    auto scout = std::ranges::max_element(available, {}, [&](int id) {
      auto &u = w.objects[id];
      return 100 * u.hp / u.maxHp + (u.kind == Kind::Bowman ? 15 : 0);
    });
    auto &u = w.objects[*scout];
    signExpedition(t,*t.find(u.id),u);
    w.issue(u, {Task::Move, 0, goal});
    u.urgent = true;
    change(c, Scout, w.tick, std::max(day / 2, int(tickRate * (8 + distance(u.p,goal)/2.55f))));
    c.away = c.sent = 1;
    --c.ready;
    return;
  }
  if (c.ready - c.reserve < c.minimum) {
    c.block = WarBlock::Troops;
    return;
  }
  // Keep an infantry front even when there are many archers on the roster.
  auto infantry=[&](int id){
    const auto& u=w.objects[id];
    return u.kind==Kind::Worker?offeredWeapon(w,*t.find(id))!=Resource::Bow:u.kind!=Kind::Bowman;
  };
  auto front = std::ranges::find_if(available, infantry);
  if (front == available.end()) {
    c.block = WarBlock::Troops;
    return;
  }
  std::iter_swap(available.begin(), front);
  int funding = side.stock[0] + side.stock[3] / WarCouncil::marchPay;
  if(funding<c.minimum&&famine&&c.reason==Resource::Food&&c.minimum==WarCouncil::minimumForce){
    // Only volunteers not already owed march pay can front a sortie.
    // Keep the march small and leave the garrison's reserve untouched.
    std::erase_if(available,[&](int id){return t.find(id)->marchOwed!=0;});
    if(int(available.size())-c.reserve>=c.minimum&&
       std::ranges::any_of(available,infantry)){
      std::stable_partition(available.begin(),available.end(),infantry);
      funding=c.minimum;
    }
  }
  if (funding < c.minimum) {
    c.block = WarBlock::Funds;
    return;
  }
  int force = std::min({funding, int(available.size()) - c.reserve, maxSelection});
  if(force<c.minimum){c.block=WarBlock::Funds;return;}
  if (raid && !intel.storming) {
    force = std::min(force, raiders::expedition(c.minimum, c.cause()->shortage()));
    std::stable_partition(available.begin(), available.end(),infantry);
  }
  available.resize(force);
  intel.holdingSince = 0;
  change(c, Muster, w.tick, 8 * tickRate);
  ++c.declarations;
  c.ready -= int(available.size());
  c.sent = c.away = int(available.size());
  intel.quoteAtDeparture = t.market.listings[c.rival].serial;
  towns[c.rival].war.incoming[player] = {
      c.reason, w.tick, intel.storming ? 0 : std::min(c.cause()->shortage(), WarCouncil::termsLimit)};
  // Close new offers and return any undelivered payment. A completed
  // exchange remains binding, even when its cart has yet to get home.
  for (int seat : {player, c.rival}) {
    int other = seat == player ? c.rival : player;
    for (auto &r : towns[seat].adults) {
      auto &u = w.objects[r.id];
      if (u.tradePartner != other)
        continue;
      u.tradePartner = -1;
      if (r.agreement.stage == Delivery::Import)
        returnLoad(r, u);
    }
  }
  listings();
  auto notice = w.config.slots[player].name + (intel.storming ? " marches on " : " declared war on ") +
                w.config.slots[c.rival].name +
                (intel.storming ? std::string(" to take the town.") : " over " + std::string(name(c.reason)) + ".");
  w.notify(player, notice, c.objective);
  w.notify(c.rival, notice, c.objective);
  muster(player, available, side.capital + (c.objective - side.capital).unit() * 12.f);
}
} // namespace battle::rts
