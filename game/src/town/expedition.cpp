#include "community.hpp"

namespace battle::rts {
constexpr float handOff = 1.55f;
bool Community::atStore(const Object &u, const Object &store) {
  return u.active() && distance(u.p, store.p) <= store.radius() + handOff;
}

// Called only while the reported position is visible to this party.
const Object *Community::observedStore(const WarCouncil &c) const {
  for (int id : w.structures) {
    const auto &b = w.objects[id];
    if (b.owner == c.rival && b.kind == c.site && b.p == c.objective && b.alive() && b.complete())
      return &b;
  }
  return nullptr;
}

void Community::signExpedition(TownView& t,Resident& r,Object& u){
  if(u.kind==Kind::Worker){
    u.levy=true;
    r.fieldRole=FieldRole::Levy;
    wearOwn(t,r,u,w.personSeed(r.id),w.tick);
  }
  r.post={Duty::Expedition};
}

void Community::finishExpedition(TownView& t,Resident& r,Object& u){
  if(u.kind==Kind::Worker&&u.levy&&!r.directed){
    u.levy=false;
    r.fieldRole=FieldRole::None;
    // A fallen resident's estate is settled separately.
    if(u.alive())returnEquipment(t,r,u,w.tick);
  }
  r.post={};
}

void Community::muster(int player, const std::vector<int> &party, Point rally) {
  auto &t = towns[player];
  auto &side = w.sides[player];
  int meals = 0;
  for (int id : party) {
    auto &r = *t.find(id);
    signExpedition(t,r,w.objects[id]);
    // Food leaves spendable stores. Where food itself is scarce, families
    // can instead agree to provision the march for an extra payment.
    if (side.stock[0] && (t.war.reason != Resource::Food || side.stock[3] < WarCouncil::marchPay)) {
      --side.stock[0];
      ++meals;
    } else if(side.stock[3]<WarCouncil::marchPay){
      r.marchOwed=WarCouncil::marchPay;
      auto& trust=t.families[r.family].civic.trust;
      trust=std::max(0,trust-3);
      t.log(w.tick,r,Entry::MarchCredit,Resource::Gold,0,r.marchOwed);
    } else {
      side.stock[3] -= WarCouncil::marchPay;
      t.pay(r, WarCouncil::marchPay);
      t.log(w.tick, r, Entry::Wages, Resource::Gold, 0, WarCouncil::marchPay);
    }
  }
  pollFamilies(t);
  if (meals)
    t.record(w.tick, Entry::MarchSupplies, Resource::Food, meals);
  w.apply(player, {Verb::Go, 0, 0, rally, party});
}

void Community::endWar(int player) {
  auto &c = towns[player].war;
  if (c.rival >= 0)
    towns[c.rival].war.incoming[player] = {};
  c.stage = WarStage::Return;
  c.since = w.tick;
  c.until = w.tick + day;
  c.block = WarBlock::None;
  c.approved = false;
  listings();
}

void Community::recall(int player, WarOutcome outcome) {
  auto &t = towns[player];
  auto &c = t.war;
  if ((outcome == WarOutcome::Losses || outcome == WarOutcome::Outnumbered) && c.stage == WarStage::March) {
    // Repeatedly sending the same small party after a rout can strip a
    // settlement of its last workers. Allow time for the watch to rebuild.
    auto &intel = reports[player];
    intel.lostRival = c.rival;
    intel.lostUntil = w.tick + 3 * day;
    intel.regroup = std::max(c.observed, c.sent + std::max(1, c.sent / 4));
  }
  if (c.stage == WarStage::Collect)
    releaseTerms(player);
  if (reports[player].storming)
    retireRam(player);
  endWar(player);
  c.outcome = outcome;
  bringHome(player);
}

void Community::bringHome(int player) {
  auto &t = towns[player];
  auto &c = t.war;
  c.away = c.carried = 0;
  for (auto &r : t.adults) {
    if (r.post.duty != Duty::Expedition)
      continue;
    auto &u = w.objects[r.id];
    int id = r.post.site;
    if (!w.valid(id))
      id = w.nearestStore(player, u.p);
    if (id && atStore(u, w.objects[id])) {
      if (r.post.spoils) {
        t.balance(w.sides[player], c.reason) += r.post.spoils;
        c.delivered += r.post.spoils;
        t.log(w.tick, r, Entry::Recovered, c.reason, r.post.spoils);
      }
      finishExpedition(t,r,u);
      w.issue(u, {});
    } else if (!id || w.tick >= c.until) {
      if (r.post.spoils)
        t.log(w.tick, r, Entry::Lost, c.reason, r.post.spoils);
      finishExpedition(t,r,u);
      w.issue(u, {});
    } else {
      ++c.away;
      c.carried += r.post.spoils;
      if (r.post.site != id || u.order.task != Task::Move || u.order.target != id) {
        r.post.site = id;
        w.issue(u, {Task::Move, id, w.objects[id].p, true});
        if (c.outcome == WarOutcome::Treaty)
          u.order.passage = int8_t(c.rival);
      }
    }
  }
  if (c.away)
    return;
  if ((c.outcome == WarOutcome::Captured || c.outcome == WarOutcome::Treaty) && !c.delivered)
    c.outcome = WarOutcome::Losses;
  c.stage = WarStage::Recover;
  c.since = w.tick;
  c.until = w.tick + (c.outcome == WarOutcome::Relieved ? day / 4
                      : c.outcome == WarOutcome::Treaty ? 2 * day
                                                        : day);
  if (c.delivered)
    w.notify(player,
             "The watch returned with " + std::to_string(c.delivered) + " " + std::string(name(c.reason)) +
                 ".",
             w.sides[player].capital);
}

// No stock is inspected until the expedition has driven the defenders
// away and actually reached the site. Houses, contracts, listings and
// visiting carts are all separate from uncommitted public inventory.
void Community::takeStores(int player, const std::vector<int> &party) {
  auto &t = towns[player];
  auto &c = t.war;
  auto &holding = reports[player].holdingSince;
  if (w.sight[player].at(c.objective) != 2) {
    holding = 0;
    return;
  }
  const Object *site = observedStore(c);
  if (!site) {
    recall(player, WarOutcome::Empty);
    return;
  }
  std::vector<int> carriers;
  for (int id : party) {
    auto &u = w.objects[id];
    if (atStore(u, *site))
      carriers.push_back(id);
    // Once the store is seen, close the last few metres around the
    // building's footprint. Do not interrupt an attack in progress.
    if (!u.enemy && u.order.target != site->id && distance(u.p, site->p) < 18.f)
      w.issue(u, {Task::AttackMove, site->id, site->p, true});
  }
  if (carriers.empty()) {
    holding = 0;
    return;
  }
  for (int id : w.actors) {
    const auto &u = w.objects[id];
    if (!u.active() || !w.allied(c.rival, u.owner) || !u.armedThreat() || !w.visible(player, u))
      continue;
    if (distance(u.p, site->p) <= site->radius() + std::max(6.f, w.range(u))) {
      holding = 0;
      return;
    }
  }
  // Establish control instead of emptying a store on first contact.
  if (!holding)
    holding = w.tick;
  if (w.tick - holding < 2 * tickRate)
    return;
  auto &victim = towns[c.rival];
  auto &stock = victim.balance(w.sides[c.rival], c.reason);
  int remaining = std::min({stock, c.cause()->shortage(), int(carriers.size()) * WarCouncil::carryLimit});
  if (!remaining) {
    if (!stock) {
      auto &intel = reports[player];
      intel.depleted[c.rival][warIndex(c.reason)] = {c.objective, w.tick + 4 * day, intel.quoteAtDeparture};
    }
    recall(player, WarOutcome::Empty);
    return;
  }
  stock -= remaining;
  victim.record(w.tick, Entry::Plundered, c.reason, remaining);
  w.notify(c.rival, "Raiders took " + std::to_string(remaining) + " " + std::string(name(c.reason)) + ".",
           site->p);
  for (int id : carriers) {
    auto &r = *t.find(id);
    r.post.spoils = std::min(remaining, WarCouncil::carryLimit);
    remaining -= r.post.spoils;
    if (!remaining)
      break;
  }
  recall(player, WarOutcome::Captured);
}
} // namespace battle::rts
