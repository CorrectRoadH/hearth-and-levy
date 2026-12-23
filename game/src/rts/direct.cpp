#include "world.hpp"
#include "homes.hpp"
#include "terrain.hpp"

namespace battle::rts {
using enum Kind;

float eyeHeight(const Object &u) {
  return 1.64f * people::bodyScale(u.appearance);
}

float exertion(const Object &u, float tick) {
  return std::clamp((tick - u.stanceSince) / (u.bow() ? drive::drawTicks : drive::heavyTicks), 0.f,
                    1.f);
}

int actionTicks(const Object &u) {
  const int period = u.cooldown();
  switch (u.stance) {
  case Stance::Quick:
    return std::max(11, period * 3 / 4);
  case Stance::Power:
    return std::max(17, period);
  case Stance::Bash:
    return 11;
  case Stance::Loose:
    return 12;
  default:
    return std::max(1, period);
  }
}
int contactTick(const Object &u) {
  if (u.stance == Stance::Loose)
    return 0;
  if (u.stance == Stance::Power || u.stance == Stance::Bash)
    return actionTicks(u) / 3;
  return int(actionTicks(u) * contact);
}
// The first frames wind up on the chosen side. As the hold lengthens,
// both the public skeleton and the hands carry the blade overhead.
float raisedGuard(const Object &u, float tick) {
  if (u.bow() || u.spear() || u.throwing() || u.strike == Strike::thrust || u.strike == Strike::overhead)
    return 0.f;
  const auto lift = [](float held) { return ease((held - 2.f) / (drive::heavyTicks - 2.f)); };
  if (u.stance == Stance::WindUp)
    return lift(tick - u.stanceSince);
  if (u.stance == Stance::LetDown)
    return lift(u.preparation * (1 - ease((tick - u.stanceSince) / drive::lowerTicks)));
  if (u.stance != Stance::Quick || !u.preparation)
    return 0.f;
  const float elapsed = tick - u.swing;
  return lift(u.preparation + std::min(0.f, elapsed)) * (1 - ease(elapsed / (.82f * contactTick(u))));
}

float actionPhase(const Object &u, float tick) {
  if (u.stance == Stance::WindUp) {
    const float raised = exertion(u, tick);
    return u.bow() ? (contact - .028f) * raised : .32f * ease(raised);
  }
  if (u.stance == Stance::LetDown) {
    if (!u.bow())
      return .32f * ease(float(u.preparation) / drive::heavyTicks) *
             (1 - ease((tick - u.stanceSince) / drive::lowerTicks));
    const float raised = float(u.preparation) / drive::drawTicks;
    return (contact - .028f) * raised * (1 - ease((tick - u.stanceSince) / drive::lowerTicks));
  }
  if (u.stance == Stance::Loose && tick < u.swing)
    return (contact - .028f) * std::max(0.f, u.preparation + tick - u.swing) / drive::drawTicks;
  if (u.swing < 0)
    return 1.f;
  if (tick < u.swing && (u.stance == Stance::Power || u.stance == Stance::Quick))
    return .32f * ease((u.preparation + tick - u.swing) / drive::heavyTicks);
  float span = float(actionTicks(u)), hit = float(contactTick(u));
  const float elapsed = std::clamp(tick - u.swing, 0.f, span);
  // Releasing partway through a wind-up should continue from that pose.
  const float start = u.stance == Stance::Power || u.stance == Stance::Quick
                          ? .32f * ease(float(u.preparation) / drive::heavyTicks)
                          : 0.f;
  if (hit > 0 && elapsed < hit)
    return start + (contact - start) * elapsed / hit;
  return contact + (1 - contact) * (elapsed - hit) / (span - hit);
}

namespace {
bool openGround(const Object &o) {
  return ((o.kind == Farm || o.kind == Pasture) && o.complete()) ||
         (fortification(o.kind) && !o.raisedWall());
}
// Reject a reach through a wall or through the corner of another building.
// Use the same oriented wall footprint as the arrow sweep.
bool clearReach(const World &w, const Object &u, const Object &target, Point goal) {
  Point d = goal - u.p;
  if (d.sq() < .01f)
    return true;
  for (int id : w.structures) {
    const auto &b = w.objects[id];
    if (id == target.id || !b.alive() || !w.visible(u.owner, b))
      continue;
    if (fortification(b.kind)) {
      if (b.blocksReach(u.p, goal))
        return false;
      continue;
    }
    if (openGround(b))
      continue;
    const Point relative = b.p - u.p;
    float f = std::clamp(dot(relative, d) / d.sq(), 0.f, 1.f);
    if (f <= 0.f)
      continue;
    const Point offset = relative - d * f;
    if (offset.sq() < sq(b.radius() * .92f))
      return false;
  }
  return true;
}
} // namespace

Interaction focusAt(const World &w, const Object &u, float yaw, float pitch, float preview) {
  const Point ahead = drive::forward(yaw);
  const bool delivery = u.order.task == Task::Deposit || u.order.task == Task::Trade;
  Interaction best;
  float score = 1e6f;
  if (pitch > .87f)
    return {};
  auto consider = [&](const Object &o, Point focus, float radius, float reach, int animal = 0) {
    const Point delta = focus - u.p;
    if (delta.sq() > sq(radius + reach + preview))
      return;
    const float gap = distance(focus, u.p) - radius;
    const float alignment = dot(ahead, delta.unit());
    const bool underfoot = (o.kind == Farm || o.kind == Pasture) && gap < 0;
    const bool threshold = residence(o.kind) && gap < .7f;
    if (alignment < (animal ? .72f : .56f) && !underfoot && !threshold)
      return;
    // Prefer something reachable to a distant preview. An individual
    // sheep takes priority over the field below it, even under the nose.
    const float rank = std::max(0.f, gap) + (1 - alignment) * 2.9f + (gap > reach ? 8.f : 0.f) -
                       (animal ? 3.5f : 0.f) + (o.kind == Pasture && !animal ? 2.8f : 0.f);
    if (rank >= score || !clearReach(w, u, o, focus))
      return;
    best = {o.id, animal, gap, reach};
    score = rank;
  };
  auto inspect = [&](int id) {
    const auto &o = w.objects[id];
    if (!o.alive() || !w.visible(u.owner, o))
      return;
    if (!delivery) {
      if (o.owner >= 0 && o.owner != u.owner &&
          !(bandit(u.owner) && o.owner<players && (store(o.kind)||o.kind==Market) && o.complete()))
        return;
      if (bandit(u.owner) && o.owner<0 && o.kind!=Tree && o.kind!=Berries && o.kind!=Rock)
        return;
      if (!building(o.kind) && (!resource(o.kind) || !o.amount || u.kind != Worker))
        return;
    }
    bool construction = building(o.kind) && (!o.complete() || o.hp < o.maxHp);
    bool door = residence(o.kind) && (delivery || !construction);
    Point focus = door ? homeDoor(o, w.config.slots[o.owner].faction) : o.p;
    float reach = door                          ? drive::doorReach
                  : u.order.task == Task::Trade ? drive::tradeReach
                  : delivery                    ? drive::storeReach
                  : construction                ? drive::buildReach
                  : o.kind == Market            ? drive::tradeReach
                  : o.kind == Farm              ? 0.f
                  : building(o.kind)            ? drive::storeReach
                                                : 1.06f;
    consider(o, focus, door ? 0.f : o.radius(), reach);
  };
  if (delivery) {
    if (w.valid(u.order.target)) {
      inspect(u.order.target);
      // A house belongs to the customer. A public store can receive a
      // returning load even when another store was closer at departure.
      if (u.order.task == Task::Deposit && !residence(w.objects[u.order.target].kind))
        for (int id : w.structures) {
          const auto &o = w.objects[id];
          if (o.owner == u.owner && o.complete() && id != u.order.target &&
              (store(o.kind) || (u.kind == Trader && o.kind == Market)))
            inspect(id);
        }
    }
    return best;
  }
  // Hiding a site or leaving its work radius interrupts the same shift.
  // A worker already on site must not retarget a neighbouring foundation
  // or another sheep halfway through a stroke.
  const bool held = u.stance == Stance::Work;
  if (held && w.valid(u.order.target))
    inspect(u.order.target);
  else {
    for (int id : w.structures)
      inspect(id);
    if (u.kind == Worker)
      for (int id : w.sources)
        inspect(id);
  }
  if (u.kind == Worker && (!held || u.order.task == Task::Tend)) {
    for (const auto &sheep : w.sheep) {
      if (sheep.owner != u.owner || !w.valid(sheep.pen) || (held && sheep.shearer != u.id))
        continue;
      const auto &pen = w.objects[sheep.pen];
      if (!pen.complete() || pen.hp < pen.maxHp || !w.visible(u.owner, pen) ||
          distance(sheep.p, pen.p) >= pen.radius())
        continue;
      consider(pen, sheep.p, .25f, 1.03f, sheep.id);
    }
  }
  return best;
}

int interaction(const World &w, const Object &u, float yaw, float pitch) {
  return focusAt(w, u, yaw, pitch).site;
}

int aimedEnemy(const World &w, const Object &u, float yaw, float pitch, float reach, float breadth) {
  const auto ahead = drive::forward(yaw);
  float best = 1e6f;
  int selected = 0;
  const float eye = heightAt(u.p.x, u.p.z) + eyeHeight(u);
  auto inspect = [&](int id) {
    const auto &o = w.objects[id];
    if (id == u.id || !o.active() || !w.enemy(u.owner, o.owner) || !w.visible(u.owner, o))
      return;
    const Point d = o.p - u.p;
    if (d.sq() > sq(reach + o.radius()))
      return;
    const float forward = dot(ahead, d);
    if (forward <= 0.f)
      return;
    const float side = std::abs(dot(right(ahead), d));
    if (side > o.radius() + breadth * std::min(1.5f, forward))
      return;
    float gap = std::max(0.f, forward - o.radius());
    const float h = eye + steady::tan(pitch) * (mobile(o.kind) ? forward : gap) - heightAt(o.p.x, o.p.z);
    const float top = mobile(o.kind) ? eyeHeight(o) + .32f : fortification(o.kind) ? o.coverHeight() : 5.f;
    if (h < -.25f || h > top + .13f)
      return;
    float rank = gap + side * .72f;
    if (rank >= best || !clearReach(w, u, o, o.p))
      return;
    best = rank;
    selected = id;
  };
  for (int id : w.actors)
    inspect(id);
  for (int id : w.structures)
    inspect(id);
  return selected;
}
} // namespace battle::rts
