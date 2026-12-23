#include "archery.hpp"
#include "town/community.hpp"
#include "terrain.hpp"

namespace battle::rts {
namespace {
// Clip a swept segment to one slab of an oriented wall. The sweep is
// necessary because an arrow can cross a full wall face between ticks.
bool clip(float at, float d, float half, float &t0, float &t1) {
  if (std::abs(d) < .00001f)
    return std::abs(at) <= half;
  float a = (-half - at) / d, b = (half - at) / d;
  if (b < a)
    std::swap(a, b);
  t0 = std::max(t0, a);
  t1 = std::min(t1, b);
  return t0 <= t1;
}

// The arc is concave. A shot above both ends of a solid's footprint
// clears it. Otherwise locate the first descending contact with its top.
bool firstBelow(const Missile &shot, float top, float &near, float far) {
  if (shot.bowHeight(near) <= top)
    return true;
  if (shot.bowHeight(far) > top)
    return false;
  for (int i = 0; i < 10; ++i) {
    float mid = (near + far) * .5f;
    if (shot.bowHeight(mid) > top)
      near = mid;
    else
      far = mid;
  }
  near = far;
  return true;
}

// Clip against the actual boards. The navigation grid reserves the crossing
// as a gate shuts, but the remaining gap still admits an arrow or spear.
bool clipCover(const Object &wall, Point a, Point delta, const Missile *arrow, float begin, float &first) {
  if (!wall.hasCover())
    return false;
  const Point facing{steady::sin(wall.angle), steady::cos(wall.angle)};
  const Point along = right(facing);
  auto panel = [&](Point centre, Point axis, float width) {
    float near = begin, far = first;
    Point offset = a - centre, normal = right(axis);
    if (!clip(dot(offset, axis), dot(delta, axis), width, near, far) ||
        !clip(dot(offset, normal), dot(delta, normal), wall.halfDepth(), near, far))
      return false;
    if (arrow) {
      const float top = heightAt(wall.p.x, wall.p.z) + wall.coverHeight();
      if (!firstBelow(*arrow, top, near, far))
        return false;
    }
    first = near;
    return true;
  };
  if (wall.kind != Kind::Gate || wall.gate == Object::gateTicks)
    return panel(wall.p, along, wall.halfSpan());
  const float angle = wall.gateAngle();
  bool hit = false;
  for (float side : {-1.f, 1.f}) {
    Point hinge = wall.p + along * (side * Object::hinge);
    Point axis = along * (-side * steady::cos(angle)) - facing * steady::sin(angle);
    hit |= panel(hinge + axis * .80f, axis, .93f);
  }
  return hit;
}
} // namespace
bool Object::blocksReach(Point from, Point to) const {
  float first = 1.f;
  return clipCover(*this, from, to - from, nullptr, 0.f, first);
}

void Missile::aimAtGroundPoint() {
  startHeight = heightAt(a.x, a.z) + (tower ? towerHeight : stone ? 1.68f : 1.58f);
  endHeight = heightAt(b.x, b.z) + (low ? .12f : tower ? 1.f : stone ? 1.12f : 1.52f);
}

int World::wallCover(Point a, Point b, const Missile *arrow, float begin, float end, float *firstHit) const {
  if (!managed || !hasWalls)
    return 0;
  const Point delta = b - a;
  auto mid = a + delta * ((begin + end) * .5f);
  float radius = 2.65f + std::sqrt(delta.sq()) * (end - begin) * .5f;
  float first = end;
  int obstacle = 0;
  space.around(mid, radius, [&](int id) {
    const auto &wall = objects[id];
    if (wall.alive() && clipCover(wall, a, delta, arrow, begin, first))
      obstacle = id;
  });
  if (firstHit && obstacle)
    *firstHit = first;
  return obstacle;
}

// Both managed bow modes sweep each moving target in its own frame. This
// catches a runner crossing the shaft between host ticks. A hit on cover
// or an ally stops the shot even though friendly fire is disabled.
bool World::arrowImpact(Missile &shot, float begin, float end, Community *host) {
  Point delta = shot.b - shot.a;
  float first = end;
  int hit = wallCover(shot.a, shot.b, &shot, begin, end, &first);
  auto board = practice::Contact::Miss;
  auto test = [&](int id) {
    const auto &v = objects[id];
    if (!v.active() || v.id == shot.from || v.hasCover() || v.kind == Kind::Berries)
      return;
    // A low shot still has to reach the footprint. An intervening field
    // is open ground, and a freely aimed player shot must actually dip low.
    const bool low = v.lowTarget();
    if (low && !shot.draw && id != shot.target)
      return;
    // Only a shot originating at the garrison's own firing point can
    // leave through its platform. A nearby friendly tower is still cover.
    if (garrisonLimit(v.kind) && v.owner == shot.owner && v.p == shot.a)
      return;
    if (v.kind == Kind::Range && v.owner == shot.owner && v.complete()) {
      auto yard = practice::intersect(shot, v, begin, first);
      if (yard != practice::Contact::Miss) {
        board = yard;
        hit = id;
      }
      return;
    }
    bool man = mobile(v.kind);
    Point movement = man ? v.p - v.prev : Point{};
    Point p = shot.a + delta * begin - (man ? v.prev : v.p);
    Point d = delta * (end - begin) - movement;
    float radius = man ? v.radius() + .05f : v.kind == Kind::Tree ? .26f : v.radius() * .90f;
    float a = d.sq(), b = dot(p, d), c = p.sq() - radius * radius;
    float disc = b * b - a * c;
    if (disc < 0 || (a < 1e-9f && c > 0))
      return;
    float near = a > 1e-9f ? std::max(0.f, (-b - std::sqrt(disc)) / a) : 0.f;
    float far = a > 1e-9f ? std::min(1.f, (-b + std::sqrt(disc)) / a) : 1.f;
    if (near > far)
      return;
    float t = begin + near * (end - begin);
    if (t >= first)
      return;
    const float top = low ? .42f : man ? eyeHeight(v) + .18f :
                      v.kind == Kind::Rock || v.kind == Kind::Ore ? 1.08f : 4.5f;
    if (!firstBelow(shot, heightAt(v.p.x, v.p.z) + top, t, begin + far * (end - begin)) || t >= first)
      return;
    first = t;
    board = practice::Contact::Miss;
    hit = id;
  };
  const auto midpoint = shot.a + delta * ((begin + end) * .5f);
  const float reach = std::sqrt(delta.sq()) * (end - begin) * .5f + .65f;
  space.contacts(midpoint, reach, test);
  // The neutral trading post is the widest static resource.
  space.terrainAround(midpoint, reach + spec(Kind::Post).radius, test);
  // Preserve the final tangent, never the victim or the shooter's identity.
  // Only stable surfaces can retain the arrow after the missile expires.
  auto embed = [&](int surface) {
    if (shot.stone)
      return;
    Point p = shot.a + delta * first;
    const float vertical = shot.endHeight - shot.startHeight + shot.bowArc() * (1 - 2 * first);
    shafts.push_back({tick, surface, p, shot.bowHeight(first), steady::atan2(delta.x, delta.z),
                      steady::atan2(vertical, std::sqrt(delta.sq()))});
  };
  auto groundHit = [&](float time) {
    Point p = shot.a + delta * time;
    return shot.bowHeight(time) <= heightAt(p.x, p.z);
  };
  if (groundHit(first)) {
    float lo = begin;
    for (int i = 0; i < 8; ++i) {
      float mid = (lo + first) * .5f;
      if (groundHit(mid))
        first = mid;
      else
        lo = mid;
    }
    embed(0);
    return true;
  }
  if (!hit)
    return false;
  const auto &victim = objects[hit];
  if (victim.hasCover() || board != practice::Contact::Miss)
    embed(hit);
  if (host && !shot.stone && shot.draw > 0 && (board == practice::Contact::Straw || board == practice::Contact::Bull))
    host->feedback(objects[shot.from],
                   board == practice::Contact::Bull ? Result::Bullseye : Result::Target);
  const bool deliberate = shot.draw > 0 || (shot.focused && shot.target == hit);
  if (enemy(shot.owner, victim.owner) && (deliberate || !safeConduct(shot.owner, victim))) {
    // Carry launch energy in flight. Resolve armour, facing and accidental
    // interceptions against the physical victim at impact, even if the
    // shooter has since put the bow away.
    int force = shot.damage;
    if (shot.draw > 0) {
      const float scale = shot.stone ? .72f + .28f * shot.draw : .38f + .94f * shot.draw;
      force = std::max(1, int(std::lround(force * scale)));
    }
    force = projectileDamage(force, shot.tower, shot.a, victim, shot.stone);
    hits.push_back({shot.from, hit, force, false, true, shot.a});
  }
  return true;
}

void World::impacts(Community *host) {
  for (auto &shot : missiles) {
    if (shot.start >= tick)
      continue;
    float dt = 1.f / (shot.arrive - shot.start);
    if (managed || shot.draw > 0 || shot.stone) {
      if (!shot.draw && tick == shot.start + 1)
        shot.aimAtGroundPoint();
      if (arrowImpact(shot, (tick - shot.start - 1) * dt, (tick - shot.start) * dt, host))
        shot.arrive = tick;
      continue;
    }
    if (shot.arrive != tick || !valid(shot.target))
      continue;
    auto &victim = objects[shot.target];
    if (victim.active() && (victim.p - shot.b).sq() < sq(victim.radius() + 1.15f))
      hits.push_back({shot.from, shot.target, shot.damage, false, true, shot.a});
  }
  std::erase_if(missiles, [&](const auto &shot) { return shot.arrive <= tick; });
  // Hundreds of simultaneous wall strikes must not invalidate the next
  // guest snapshot. Only old lodged shafts expire early, never live shots.
  if (shafts.size() > EmbeddedArrow::limit)
    shafts.erase(shafts.begin(), shafts.end() - EmbeddedArrow::limit);
}
} // namespace battle::rts
