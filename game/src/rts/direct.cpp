#include "world.hpp"
#include "homes.hpp"
#include "terrain.hpp"

namespace battle::rts {
using enum Kind;

float eyeHeight(const Object &u) {
  return 1.64f * people::bodyScale(u.appearance);
}

float exertion(const Object &u, float tick) {
  return std::clamp((tick - u.stanceSince) / (u.kind == Bowman ? drive::drawTicks : drive::heavyTicks), 0.f,
                    1.f);
}

int actionTicks(const Object &u) {
  const int period = spec(u.kind).cooldown;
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
float actionPhase(const Object &u, float tick) {
  if (u.stance == Stance::WindUp) {
    const float raised = exertion(u, tick);
    return u.kind == Bowman ? (contact - .028f) * raised : .32f * ease(raised);
  }
  if (u.stance == Stance::LetDown) {
    const float raised = float(u.preparation) / drive::drawTicks;
    return (contact - .028f) * raised * (1 - ease((tick - u.stanceSince) / drive::lowerTicks));
  }
  if (u.stance == Stance::Loose && tick < u.swing)
    return (contact - .028f) * std::max(0.f, u.preparation + tick - u.swing) / drive::drawTicks;
  if (u.swing < 0)
    return 1.f;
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
  return ((o.kind == Farm || o.kind == Pasture) && o.complete()) || (o.kind == Wall && !o.raisedWall());
}
// Reject a reach through a wall or through the corner of another building.
// Use the same oriented wall footprint as the arrow sweep.
bool clearReach(const World &w, const Object &u, const Object &target, Point goal) {
  Point d = goal - u.p;
  if (d.sq() < .01f)
    return true;
  for (int id : w.structures) {
    const auto &b = w.objects[id];
    if (id == target.id || !b.alive() || openGround(b) || !w.visible(u.owner, b))
      continue;
    const Point relative = b.p - u.p;
    float f = std::clamp(dot(relative, d) / d.sq(), 0.f, 1.f);
    if (f <= 0.f)
      continue;
    const Point offset = relative - d * f;
    if (b.kind == Wall) {
      auto normal = drive::forward(b.angle);
      if (std::abs(dot(offset, normal)) < .607f && std::abs(dot(offset, right(normal))) < .95f)
        return false;
    } else if (offset.sq() < sq(b.radius() * .92f))
      return false;
  }
  return true;
}
} // namespace

int interaction(const World &w, const Object &u, float yaw, float pitch) {
  const Point ahead = drive::forward(yaw);
  int best = 0;
  float score = 1e6f;
  if (pitch > .87f)
    return 0;
  auto inspect = [&](int id) {
    const auto &o = w.objects[id];
    if (!o.alive() || !w.visible(u.owner, o))
      return;
    const bool deposit = u.order.task == Task::Deposit || u.order.task == Task::Trade;
    if (deposit) {
      if (u.order.target != o.id)
        return;
    } else {
      if (u.kind != Worker)
        return;
      if (o.owner >= 0 && o.owner != u.owner)
        return;
      if (o.complete() && o.hp == o.maxHp && !resource(o.kind) && o.kind != Market)
        return;
      if (!o.complete() && !building(o.kind))
        return;
    }
    bool door = deposit && residence(o.kind);
    Point focus = door ? homeDoor(o, w.config.slots[o.owner].faction) : o.p;
    Point delta = focus - u.p;
    float gap = std::sqrt(delta.sq()) - (door ? 0.f : o.radius());
    const bool construction = building(o.kind) && (!o.complete() || o.hp < o.maxHp);
    float reach = door ? drive::doorReach
                  : u.order.task == Task::Trade ? drive::tradeReach
                  : deposit ? drive::storeReach
                  : construction ? drive::buildReach
                  : o.kind == Farm ? 0.f : 1.06f;
    if (gap > reach)
      return;
    const float alignment = dot(ahead, delta.unit());
    if (alignment < .56f && !(o.kind == Farm && gap < 0) && !(door && gap < .7f))
      return;
    float rank = std::max(0.f, gap) + (1 - alignment) * 1.9f;
    if (rank >= score || !clearReach(w, u, o, focus))
      return;
    best = id;
    score = rank;
  };
  if (u.order.task == Task::Deposit || u.order.task == Task::Trade) {
    if (w.valid(u.order.target))
      inspect(u.order.target);
  } else {
    for (int id : w.structures)
      inspect(id);
    for (int id : w.sources)
      inspect(id);
  }
  return best;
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
    const float h = eye + std::tan(pitch) * (mobile(o.kind) ? forward : gap) - heightAt(o.p.x, o.p.z);
    const float top = mobile(o.kind) ? eyeHeight(o) + .32f : o.kind == Wall ? 2.65f : 5.f;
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
