#include "community.hpp"
#include "handwork.hpp"

namespace battle::rts {
using enum Kind;

void Community::feedback(Object &u, Result result) {
  auto &c = playerView(seatOf(u.owner)).control;
  if (c.resident != u.id)
    return;
  c.feedback = w.tick;
  c.result = result;
}

std::string Community::control(int player, const Command &c) {
  auto &t = playerView(player);
  auto &pilot = controllers[player];
  auto &state = t.control;
  if (!c.ids.empty() || !c.target || !w.valid(c.target) || w.objects[c.target].owner != player + (t.hero.outlaw ? players : 0))
    return "Select one of your residents.";
  auto *r = t.find(c.target);
  auto &u = w.objects[c.target];
  if (!r || u.kind == Ram)
    return "Select a resident.";
  if (c.verb == Verb::Possess) {
    if(t.hero.outlaw){
      if(c.value||state.resident||u.controlled()||!u.active())
        return "Your hero is unavailable.";
      w.issue(u,{});
      u.pose(Stance::Ready,w.tick);
      state={u.id,u.endurance};
      pilot={};
      pilot.received=w.tick;
      pilot.yaw=u.angle;
      return {};
    }
    if(u.afloat)return "Wait for this rower to land before taking control.";
    if (c.value || state.resident || u.controlled())
      return "Already in direct control.";
    // A tailor or a runner already holds the goods. Do not turn their
    // transaction into a second copy by interrupting it partway through.
    if (r->trip.active())return "Recall the traveller before taking control.";
    if (r->fitting || r->visit.carrying() || t.committed(*r))
      return "Let this resident finish the delivery first.";
    // Indoors, the actor's stored position is the closed threshold. Give
    // control on the walkable street at the end of the normal exit path.
    const int entrance = u.inside ? u.inside : std::abs(u.doorway);
    const bool atHome = w.valid(entrance) && residence(w.objects[entrance].kind);
    Point landing{};
    if (atHome) {
      const auto &house = w.objects[entrance];
      landing = w.streetLanding(house);
      if (!w.nav.clear(landing))
        return "The front steps are blocked.";
    }
    if (r->visit.active())
      finishVisit(*r, u, false);
    // Preserve the actual seed and the paid work already done by the
    // resident we are stepping into. Another worker must not claim the
    // same row while the camera settles. Time spent idle earns no progress.
    const bool sowing = r->job == Job::Sow && u.order.task == Task::Sow && !u.inside && !u.load &&
                        r->agreement.active() && w.valid(u.order.target) &&
                        w.objects[u.order.target].field.sower == u.id &&
                        interaction(w, u, u.angle, 0) == u.order.target;
    if (!sowing && !u.load && r->agreement.active())
      cancel(*r, u);
    leave(u);
    if (atHome) {
      u.prev = u.p = u.landing = landing;
      u.angle = u.lastAngle = w.objects[entrance].angle;
      u.doorway = 0;
      u.velocity = {};
    }
    if (u.load) {
      if (r->agreement.stage != Delivery::Import && r->agreement.stage != Delivery::Export)
        returnLoad(*r, u);
    } else if (!sowing)
      w.issue(u, {});
    r->manualUntil = 0;
    clearPost(t, *r);
    u.parrying = -100;
    u.pose(Stance::Ready, w.tick);
    u.lookPitch = 0;
    state = {u.id, u.endurance};
    pilot = {};
    pilot.received = w.tick;
    pilot.yaw = u.angle;
    if (sowing)
      pilot.sowUntil = std::min(w.tick + 8 * tickRate, r->agreement.due);
    return {};
  }
  if (state.resident != c.target || !u.controlled())
    return "You are no longer controlling this resident.";
  if (c.verb == Verb::Relinquish) {
    relinquish(player);
    return {};
  }
  if ((c.value & ~drive::Mask) || std::abs(c.p.x) > pi + .0001f || std::abs(c.p.z) > drive::pitchLimit ||
      ((c.value & drive::Use) && (c.value & drive::Personal)))
    return "Invalid control input.";
  if (u.inside) {
    if (c.value)
      return "Leave the shelter first.";
    pilot.received = w.tick;
    return {};
  }
  // Preserve edges even when a complete click arrives in a single TCP batch.
  pilot.pressed |= c.value & ~pilot.buttons;
  pilot.released |= (pilot.buttons & drive::Attack) && !(c.value & drive::Attack);
  pilot.buttons = c.value;
  pilot.received = w.tick;
  pilot.yaw = c.p.x;
  pilot.pitch = c.p.z;
  return {};
}

void Community::relinquish(int player) {
  auto &t = playerView(player);
  const int id = t.control.resident;
  if (!id)
    return;
  controllers[player] = {};
  t.control = {};
  t.counter = {};
  if (id >= int(w.objects.size()))
    return;
  auto &u = w.objects[id];
  u.pose(Stance::Auto, w.tick);
  u.lookPitch = 0;
  u.swing = -1;
  if (!u.alive())
    return;
  if(t.hero.outlaw){
    w.issue(u,{Task::Guard,0,u.p});
    return;
  }
  if (auto *r = t.find(id)) {
    r->post = {};
    r->manualUntil = 0;
    if (u.load) {
      if (r->agreement.stage == Delivery::Work)
        returnLoad(*r, u);
      return; // The original job, owner, cargo and escrow continue together.
    }
    if (r->agreement.active())
      cancel(*r, u);
    w.issue(u, {});
  }
}

void Community::operate(Resident &r, Object &u, bool personal) {
  auto &pilot = controllers[u.owner];
  auto &a = r.agreement;
  const auto target = focusAt(w, u, u.angle, u.lookPitch);
  const int id = target.site;
  if (!id) {
    if (pilot.pressed & (drive::Use | drive::Personal))
      feedback(u, Result::Unavailable);
    return;
  }
  auto &site = w.objects[id];
  if (!a.active()) {
    const auto job = handJob(w, towns[u.owner], r, u, site, target.animal);
    if (job == Job::Trade) {
      // Press once to load one funded order. Keeping a key down at the
      // market cannot repeatedly reserve goods or start a second trip.
      auto &town = towns[u.owner];
      pilot.finishedUse = true;
      if (personal || !quote(town, r, u, id).quantity || !accept(r, u, job, id) || !launchCart(r, u, id)) {
        feedback(u, Result::NoShipment);
        return;
      }
      feedback(u, Result::Dispatched);
      return;
    }
    if (handBlock(w, towns[u.owner], r, u, site, job, personal) != HandBlock::None ||
        !accept(r, u, job, id, personal)) {
      feedback(u, Result::Unavailable);
      pilot.finishedUse = true;
      return;
    }
  } else if (u.order.target != id) {
    // Only returning public cargo can use a different counter. The
    // destination of a trade or a private delivery is part of its contract.
    if (u.order.task != Task::Deposit || a.stage != Delivery::Returning || !a.publicWork() || a.client ||
        !u.load || site.owner != u.owner || !site.complete() ||
        (!store(site.kind) && !(site.kind == Market && u.kind == Trader)))
      return;
    u.order.target = id;
    u.order.p = site.p;
  }
  const bool delivery = u.order.task == Task::Deposit || u.order.task == Task::Trade;
  if (!delivery && a.personal() != personal)
    return;
  u.pose(Stance::Work, w.tick);
  const float yaw = u.angle;
  const Job job = r.job;
  if (u.order.task == Task::Garrison)
    finishStation(r, u);
  else
    work(u);
  u.angle = yaw;
  u.velocity = {};
  if (!a.active() || u.order.target != id || (!delivery && a.stage != Delivery::Work)) {
    u.pose(Stance::Ready, w.tick);
    // Allow continuous construction of the same foundation in paid shifts.
    // Completing a hall must never spend the next batch of grain by accident.
    const bool buildingMore =
        job == Job::Build && w.valid(id) && (!site.complete() || site.hp < site.maxHp);
    pilot.finishedUse = !buildingMore;
    if (delivery)
      feedback(u, Result::Delivered);
    else if (!a.active() && !buildingMore)
      feedback(u, Result::Completed);
  }
}

void Community::driveResident(Object &u) {
  const int seat=seatOf(u.owner);
  auto &t = playerView(seat);
  auto &input = controllers[seat];
  auto &r = *t.find(u.id);
  if (w.tick - input.received > drive::stale) {
    input.buttons = input.pressed = 0;
    input.released = false;
    input.buffered = -1;
    if (u.stance == Stance::WindUp)
      u.pose(Stance::LetDown, w.tick);
  }
  u.angle = input.yaw;
  u.lookPitch = input.pitch;
  if (!t.hero.outlaw && u.load && !w.valid(u.order.target))
    returnLoad(r, u);
  const int keys = input.buttons;
  const Point direction = drive::direction(u.angle, keys);
  const bool moving = direction.sq() > .1f;
  const int held = keys & (drive::Use | drive::Personal);
  const int use = held ? held : input.pressed & (drive::Use | drive::Personal);
  if (input.sowUntil) {
    if (moving || w.tick >= input.sowUntil || w.tick - input.received > drive::stale ||
        ((keys | input.pressed) & drive::combat) || interaction(w, u, u.angle, u.lookPitch) != r.workplace) {
      cancel(r, u);
      input.sowUntil = 0;
    } else if (use == drive::Use)
      input.sowUntil = 0;
  }
  if (!use || (input.pressed & use))
    input.finishedUse = false;
  const bool working = use && !input.finishedUse && !moving && !striking(u.stance) &&
                       u.stance != Stance::WindUp && !((keys | input.pressed) & drive::combat) && !u.delay;
  const auto focus =
      u.stance == Stance::Work && working ? focusAt(w, u, u.angle, u.lookPitch) : Interaction{};
  if (!t.hero.outlaw && u.stance == Stance::Work &&
      (!working || focus.site != u.order.target ||
       (u.order.task == Task::Tend && focus.animal != r.agreement.craft.animal) ||
       (r.agreement.stage == Delivery::Work && r.agreement.personal() != bool(use & drive::Personal)))) {
    if (r.agreement.stage == Delivery::Work)
      cancel(r, u);
    u.pose(Stance::Ready, w.tick);
    input.finishedUse = use && !moving;
  }
  if (t.hero.outlaw && (working || u.stance==Stance::Work))
    outlawHands(u,input,working);
  else if (working && !input.finishedUse)
    operate(r, u, use & drive::Personal);
  else if (!u.load && u.kind != Trader)
    fight(u, input);
  else if (u.stance != Stance::Ready)
    u.pose(Stance::Ready, w.tick);
  if (moving) {
    const bool canRun = (u.stance == Stance::Ready || u.stance == Stance::Sprint) && !u.load;
    const bool fast = canRun && (keys & drive::Sprint) && (keys & drive::Forward) &&
                      u.endurance >= (u.stance == Stance::Sprint ? 8 : 124);
    if (fast) {
      u.pose(Stance::Sprint, w.tick);
      u.endurance -= 8;
      u.recover = w.tick + 14;
    } else if (u.stance == Stance::Sprint)
      u.pose(Stance::Ready, w.tick);
    float factor = fast ? 4.6f : (keys & drive::Back) ? 1.22f : (keys & drive::Forward) ? 1.70f : 1.42f;
    if (u.stance == Stance::Guard || u.stance == Stance::WindUp)
      factor *= .48f;
    if (striking(u.stance))
      factor *= .62f;
    if (u.load)
      factor *= .72f;
    // A sprint key is a committed first push, followed by two accelerating
    // steps. Regular walking still eases in from rest.
    const float pickup = fast ? std::max(2.6f, u.entrySpeed + 1.2f) : u.entrySpeed + .48f;
    u.velocity = direction * std::min(factor, pickup);
  } else if (u.stance == Stance::Sprint)
    u.pose(Stance::Ready, w.tick);
  t.control.stamina = u.endurance;
  input.pressed = 0;
  input.released = false;
}
} // namespace battle::rts
