#include "community.hpp"

namespace battle::rts {
using enum Kind;

void Community::feedback(Object &u, Result result) {
  auto &c = towns[u.owner].control;
  if (c.resident != u.id)
    return;
  c.feedback = w.tick;
  c.result = result;
}

std::string Community::control(int player, const Command &c) {
  auto &t = towns[player];
  auto &pilot = controllers[player];
  auto &state = t.control;
  if (!c.ids.empty() || !c.target || !w.valid(c.target) || w.objects[c.target].owner != player)
    return "Select one of your residents.";
  auto *r = t.find(c.target);
  auto &u = w.objects[c.target];
  if (!r || u.kind == Ram)
    return "Select a resident.";
  if (c.verb == Verb::Possess) {
    if (c.value || state.resident || u.controlled())
      return "Already in direct control.";
    // A tailor or a runner already holds the goods. Do not turn their
    // transaction into a second copy by interrupting it partway through.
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
    if (!u.load && r->agreement.active())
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
    } else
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
  auto &t = towns[player];
  const int id = t.control.resident;
  if (!id)
    return;
  controllers[player] = {};
  t.control = {};
  if (id >= int(w.objects.size()))
    return;
  auto &u = w.objects[id];
  u.pose(Stance::Auto, w.tick);
  u.lookPitch = 0;
  u.swing = -1;
  if (!u.alive())
    return;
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
  auto &a = r.agreement;
  const int id = interaction(w, u, u.angle, u.lookPitch);
  const bool first = u.stance != Stance::Work;
  if (!id) {
    if (first && (controllers[u.owner].pressed & (drive::Use | drive::Personal)))
      feedback(u, Result::Unavailable);
    return;
  }
  if (!a.active()) {
    const auto &o = w.objects[id];
    const bool repair = !o.complete() || o.hp < o.maxHp;
    if (!repair && o.kind == Market) {
      // An individual press takes one funded order at the market. Holding
      // E while unloading cannot start a second trip or reserve it twice.
      auto &town = towns[u.owner];
      int officer = town.market.office.resident;
      if (!(controllers[u.owner].pressed & (drive::Use | drive::Personal)))
        return;
      if (personal || o.owner != u.owner || (officer && officer != u.id) ||
          !shipment(u.owner, town, r).quantity || !accept(r, u, Job::Trade, id) || !launchCart(r, u, id)) {
        feedback(u, Result::NoShipment);
        return;
      }
      feedback(u, Result::Dispatched);
      return;
    }
    const bool seed = !repair && o.kind == Farm && !o.amount;
    Job job = repair ? Job::Build
              : seed ? Job::Sow
                     : gathering(o.kind == Farm ? o.field.planted : material(o.kind));
    if ((personal && (repair || o.kind == Farm)) || (!repair && !seed && (!o.amount || !harvest(job))) ||
        (seed && (!o.field.empty() || o.field.sower)) || !accept(r, u, job, id, personal)) {
      if (first)
        feedback(u, Result::Unavailable);
      return;
    }
  } else if (u.order.target != id)
    return;
  const bool delivery = u.order.task == Task::Deposit || u.order.task == Task::Trade;
  if (!delivery && a.personal() != personal)
    return;
  u.pose(Stance::Work, w.tick);
  const float yaw = u.angle;
  work(u);
  u.angle = yaw;
  u.velocity = {};
  if (delivery && (!u.load || u.order.target != id))
    feedback(u, Result::Delivered);
  if (!a.active() || u.order.target != id)
    u.pose(Stance::Ready, w.tick);
}

void Community::driveResident(Object &u) {
  auto &t = towns[u.owner];
  auto &input = controllers[u.owner];
  auto &r = *t.find(u.id);
  if (w.tick - input.received > drive::stale) {
    input.buttons = input.pressed = 0;
    input.released = false;
    input.buffered = -1;
    if (u.stance == Stance::WindUp)
      u.pose(u.kind == Bowman ? Stance::LetDown : Stance::Ready, w.tick);
  }
  u.angle = input.yaw;
  u.lookPitch = input.pitch;
  if (u.load && !w.valid(u.order.target))
    returnLoad(r, u);
  const int keys = input.buttons;
  const Point direction = drive::direction(u.angle, keys);
  const bool moving = direction.sq() > .1f;
  const int use = (keys | input.pressed) & (drive::Use | drive::Personal);
  const bool working = use && !moving && !striking(u.stance) && u.stance != Stance::WindUp &&
                       !(keys & (drive::Attack | drive::Guard)) && !u.delay;
  if (u.stance == Stance::Work &&
      (!working || interaction(w, u, u.angle, u.lookPitch) != u.order.target ||
       (r.agreement.stage == Delivery::Work && r.agreement.personal() != bool(use & drive::Personal)))) {
    if (r.agreement.stage == Delivery::Work)
      cancel(r, u);
    u.pose(Stance::Ready, w.tick);
  }
  if (working)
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
    float factor = fast ? 1.39f : (keys & drive::Back) ? .68f : (keys & drive::Forward) ? .91f : .8f;
    if (u.stance == Stance::Guard || u.stance == Stance::WindUp)
      factor *= .48f;
    if (striking(u.stance))
      factor *= .62f;
    if (u.load)
      factor *= .72f;
    u.velocity = direction * (spec(u.kind).speed * factor);
  } else if (u.stance == Stance::Sprint)
    u.pose(Stance::Ready, w.tick);
  t.control.stamina = u.endurance;
  input.pressed = 0;
  input.released = false;
}
} // namespace battle::rts
