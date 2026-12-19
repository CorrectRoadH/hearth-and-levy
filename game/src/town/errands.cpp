#include "community.hpp"

namespace battle::rts {
namespace {
using enum ErrandKind;
constexpr int display = 7 * tickRate;
constexpr float escortRadius = 9.f;

bool follows(const Leadership &l, ErrandKind job, Resource g) {
  if (!l.active())
    return false;
  switch (l.current) {
  case TownGoal::Food:
    return job == Supply && g == Resource::Food;
  case TownGoal::Housing:
    return job == Build || job == Repair ||
           (job == Supply && (g == Resource::Wood || g == Resource::Stone));
  case TownGoal::Trade:
    return job == Escort;
  case TownGoal::Defence:
    return job == Repair || (job == Supply && g == Resource::Ore);
  default:
    return false;
  }
}
} // namespace

bool Community::errandSite(int player, const Errand &e) const {
  if (!w.valid(e.site))
    return false;
  const auto &b = w.objects[e.site];
  switch (e.kind) {
  case Supply: {
    if (w.sight[player].at(b.p) != 2 || b.owner != -1 || !resource(b.kind) || b.kind == Kind::Farm ||
        !b.amount || material(b.kind) != e.good)
      return false;
    if (b.kind != Kind::Ore)
      return true;
    int mine = w.nearest(player, b.p, Kind::Depot);
    return mine && distance(w.objects[mine].p, b.p) <= 9.f;
  }
  case Repair:
    return b.owner == player && b.complete() && b.hp < b.maxHp &&
           w.sides[player].stock[b.kind == Kind::Wall ? 2 : 1] > 0;
  case Build:
    return b.owner == player && !b.complete();
  case Escort: {
    auto *r = towns[player].find(e.site);
    return r && b.owner == player && b.kind == Kind::Trader && b.load && r->job == Job::Trade &&
           r->agreement.stage == Delivery::Returning && r->agreement.progress &&
           r->agreement.ticket == assignments[player].cartTicket;
  }
  default:
    return false;
  }
}

// The notice board is private. Listing a job never books goods, diverts
// an NPC, changes a personal contract, or discovers a source through fog.
void Community::postErrand(int player) {
  auto &t = towns[player];
  auto &e = t.errand;
  auto &a = assignments[player];
  const auto &side = w.sides[player];
  if (w.config.slots[player].seat != Seat::Human || e.stage != ErrandStage::None || w.tick < a.nextOffer ||
      side.stock[3] < 3)
    return;

  int best = 0;
  Errand candidate;
  auto offer = [&](ErrandKind job, Resource g, int id, int goal, int base, int score) {
    if (!id || goal < 1)
      return;
    int pay = base;
    if (follows(t.leader, job, g)) {
      score += 36;
      pay += t.leader.extraPay(side.stock[3] - base);
    }
    if (a.last == job)
      score -= 13;
    if (side.stock[3] < pay || score <= best)
      return;
    best = score;
    candidate = {job, ErrandStage::Offered, g, w.tick, 0, id, goal, 0, pay, w.tick + 22 * tickRate};
  };
  for (int id : w.structures) {
    const auto &b = w.objects[id];
    if (b.owner != player || !b.alive())
      continue;
    auto good = b.kind == Kind::Wall ? Resource::Stone : Resource::Wood;
    if (!b.complete()) {
      int remaining = spec(b.kind).seconds * tickRate - b.built / 100;
      if (remaining >= tickRate)
        offer(Build, good, id, std::min(3 * tickRate, remaining), 3, b.kind == Kind::Town ? 130 : 62);
    } else if (b.hp < b.maxHp && side.stock[int(good)]) {
      int work = std::min({b.maxHp - b.hp, 78, side.stock[int(good)] * (b.kind == Kind::Wall ? 39 : 13)});
      offer(Repair, good, id, work, 4,
            b.kind == Kind::Town                            ? 150
            : b.kind == Kind::Wall || b.kind == Kind::Tower ? 118
                                                            : 81);
    }
  }
  for (auto good : warGoods) {
    const auto &d = t.war.demand[warIndex(good)];
    int missing = std::max(t.market.wanted[good], d.shortage());
    if (missing <= 0)
      continue;
    int site = wildSource(player, side.capital, gathering(good), 43);
    if (!site)
      continue;
    int amount = std::min({good == Resource::Ore ? 4 : 6, missing, w.objects[site].amount});
    int score = (d.shortage() ? 61 : 23) + std::min(missing, 24) + d.pressure / 3;
    if (good == Resource::Food && side.stock[0] < side.population)
      score += 38;
    offer(Supply, good, site, amount, amount > 3 ? 4 : 2, score);
  }
  if (std::ranges::any_of(t.adults, [&](const Resident &r) {
        return military(w.objects[r.id].kind) && r.post.duty != Duty::Expedition && !r.unpaidSince;
      })) {
    for (auto &r : t.adults) {
      auto &u = w.objects[r.id];
      if (r.job != Job::Trade || !r.agreement.progress || r.agreement.stage != Delivery::Returning ||
          u.kind != Kind::Trader || !u.load || !w.valid(u.order.target))
        continue;
      float remaining = distance(u.p, w.objects[u.order.target].p);
      if (remaining >= 29.f)
        offer(Escort, u.cargo, u.id, 3, 5, 96);
    }
  }
  e = candidate;
  if (e.kind == Escort)
    a.cartTicket = t.find(e.site)->agreement.ticket;
}

bool Community::errandEligible(const Resident &r, const Object &u, const Errand &e) {
  if (!u.active() || u.enemy || u.load || r.fitting || r.visit.active() ||
      r.post.duty == Duty::Expedition || r.post.duty == Duty::Respond || r.post.duty == Duty::Shelter ||
      u.order.passage >= 0)
    return false;
  if (e.kind == Escort)
    return military(u.kind) && !r.unpaidSince && !r.agreement.active();
  if (u.kind != Kind::Worker)
    return false;
  // Builders may join midway. Only future hits on this site count. A
  // volunteer who is merely walking the countryside can accept a paid
  // shift, but never redirect an existing cargo, purchase or deposit.
  const auto &a = r.agreement;
  if (!a.active())
    return true;
  if (a.personal() && r.job == Job::Explore && !u.controlled() && !r.freeUntil)
    return true;
  return a.publicWork() && a.stage == Delivery::Work && r.workplace == e.site &&
         (e.kind == Supply ? harvest(r.job) && !a.progress : r.job == Job::Build);
}

std::string Community::errandOrder(int player, const Command &c) {
  auto &t = towns[player];
  auto &e = t.errand;
  if (!c.ids.empty() || c.p != Point{} || c.rate || c.value > 1 || !c.serial || c.serial != e.serial)
    return "That request has changed.";
  if (c.value) {
    if (!e.active() || (c.target && c.target != e.resident))
      return "No matching assignment.";
    finishErrand(player, false);
    return {};
  }
  if (e.stage != ErrandStage::Offered || w.tick >= e.until || !errandSite(player, e))
    return "That work is no longer available.";
  auto &cash = w.sides[player].stock[3];
  if (cash < e.reward)
    return "The treasury cannot cover this reward.";
  const auto &site = w.objects[e.site];
  Resident *actor = nullptr;
  float best = 1e10f;
  for (auto &r : t.adults) {
    if (c.target && r.id != c.target)
      continue;
    auto &u = w.objects[r.id];
    if (!c.target && (u.controlled() || r.manualUntil > w.tick || r.choice != Job::Auto ||
                      r.freeUntil > w.tick || r.id == t.market.office.resident))
      continue;
    if (!errandEligible(r, u, e))
      continue;
    float score = distance(u.p, site.p) + (r.agreement.personal() ? 12.f : 0.f);
    if (score < best) {
      best = score;
      actor = &r;
    }
  }
  if (!actor)
    return e.kind == Escort ? "Choose a free, paid soldier." : "Choose an available worker.";
  auto &r = *actor;
  auto &u = w.objects[r.id];
  Job job = e.kind == Supply ? gathering(e.good) : Job::Build;
  if (e.kind != Escort && !r.agreement.publicWork() &&
      !t.shiftPay(r, job, cash - e.reward, w.sides[player].stock[0]).funded())
    return "Leave enough in the treasury to fund a normal shift too.";
  if (r.agreement.personal())
    cancel(r, u);
  cash -= e.reward;
  if (!u.controlled() && e.kind != Escort && !r.agreement.active() && !accept(r, u, job, e.site)) {
    cash += e.reward;
    return "That shift is unavailable.";
  }
  t.heldCoins += e.reward;
  e.stage = ErrandStage::Active;
  e.resident = r.id;
  e.until = w.tick + day * 3 / 4;
  assignments[player].nearTicks = 0;
  if (e.kind == Escort && !u.controlled())
    escort(r, u, site);
  t.log(w.tick, r, Entry::PostedPay, e.good, e.goal, e.reward);
  return {};
}

void Community::finishErrand(int player, bool paid) {
  auto &t = towns[player];
  auto &e = t.errand;
  if (e.stage == ErrandStage::Offered) {
    e = {};
    return;
  }
  if (!e.active())
    return;
  auto *actor = t.find(e.resident);
  t.heldCoins -= e.reward;
  paid = paid && actor && w.valid(actor->id);
  if (paid) {
    t.pay(*actor, e.reward);
    e.progress = e.goal;
    t.log(w.tick, *actor, Entry::BonusPaid, e.good, e.progress, e.reward);
    w.notify(player,
             "Request fulfilled. The household earned " + std::to_string(e.reward) + " extra coins.",
             w.objects[actor->id].p);
  } else {
    w.sides[player].stock[3] += e.reward;
    t.record(w.tick, Entry::ReturnedPay, e.good, e.progress, e.reward);
  }
  if (actor && e.kind == Escort && actor->post.duty == Duty::Field) {
    actor->manualUntil = 0;
    actor->post = {};
    auto &u = w.objects[actor->id];
    if (u.alive() && !u.controlled() && !u.enemy)
      w.issue(u, {});
  }
  e.stage = paid ? ErrandStage::Paid : ErrandStage::Ended;
  e.until = w.tick + display;
  auto &a = assignments[player];
  a.last = e.kind;
  a.nextOffer = e.until + 5 * tickRate;
}

void Community::creditWork(const Resident &r, const Object &u, bool repair, int amount) {
  auto &e = towns[u.owner].errand;
  if (!e.active() || w.tick >= e.until || r.id != e.resident || e.site != r.workplace ||
      e.kind != (repair ? Repair : Build))
    return;
  e.progress += amount;
  if (e.progress >= e.goal)
    finishErrand(u.owner, true);
}

void Community::creditDelivery(const Resident &r, const Object &u) {
  auto &t = towns[u.owner];
  auto &e = t.errand;
  if (!e.active() || !u.load || !r.agreement.publicWork() || w.tick >= e.until)
    return;
  if (e.kind == Supply && r.id == e.resident && harvest(r.job) && u.cargo == e.good) {
    e.progress = std::min(e.goal, e.progress + u.load);
    if (e.progress >= e.goal)
      finishErrand(u.owner, true);
  } else if (e.kind == Escort && r.id == e.site && errandSite(u.owner, e)) {
    const auto &guard = w.objects[e.resident];
    finishErrand(u.owner, e.progress >= e.goal && guard.active() && distance(guard.p, u.p) <= escortRadius);
  }
}

void Community::escort(Resident &r, Object &u, const Object &cart) {
  r.manualUntil = towns[u.owner].errand.until;
  r.post = {Duty::Field};
  if (u.enemy)
    return;
  // Lead the cart on its homeward leg. Reissue only after it has moved
  // appreciably so that a melee engagement or an arrow release can finish.
  Point lead = cart.p;
  if (w.valid(cart.order.target))
    lead = lead + (w.objects[cart.order.target].p - cart.p).unit() * 1.6f;
  if (distance(u.p, lead) > 2.4f && (u.order.task != Task::AttackMove || distance(u.order.p, lead) > 1.9f))
    w.issue(u, {Task::AttackMove, 0, lead});
}

void Community::maintainErrand(int player) {
  auto &t = towns[player];
  auto &e = t.errand;
  if (e.stage == ErrandStage::None)
    return;
  if (!e.active()) {
    if (w.tick >= e.until || (e.stage == ErrandStage::Offered && !errandSite(player, e)))
      e = {};
    return;
  }
  auto *r = t.find(e.resident);
  if (!r || !w.valid(e.resident) || w.tick >= e.until) {
    finishErrand(player, false);
    return;
  }
  auto &u = w.objects[r->id];
  if (e.kind == Escort) {
    if (!military(u.kind) || r->unpaidSince || !errandSite(player, e)) {
      finishErrand(player, false);
      return;
    }
    const auto &cart = w.objects[e.site];
    if (u.active() && distance(u.p, cart.p) <= escortRadius) {
      auto &near = assignments[player].nearTicks;
      e.progress = std::min(e.goal, ++near / tickRate);
    }
    if (!u.controlled() && w.tick % 5 == 0)
      escort(*r, u, cart);
    return;
  }
  if (e.kind == Supply) {
    if (!errandSite(player, e)) {
      e.site = 0;
      if (u.load && r->agreement.publicWork() && u.cargo == e.good)
        return;
      e.site = wildSource(player, u.p, gathering(e.good), 43);
      if (!e.site) {
        finishErrand(player, false);
        return;
      }
    }
  } else if (!errandSite(player, e)) {
    bool done = w.valid(e.site) && (e.kind == Build ? w.objects[e.site].complete()
                                                    : w.objects[e.site].hp == w.objects[e.site].maxHp);
    if (done && e.progress > 0)
      e.goal = std::min(e.goal, e.progress);
    finishErrand(player, done && e.progress > 0);
    return;
  }
  if (u.controlled() || u.load || r->agreement.active() || r->visit.active() || u.inside || u.enemy ||
      r->post.duty == Duty::Shelter || w.tick % tickRate)
    return;
  if (u.kind != Kind::Worker || !accept(*r, u, e.kind == Supply ? gathering(e.good) : Job::Build, e.site))
    finishErrand(player, false);
}
} // namespace battle::rts
