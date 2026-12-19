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
} // namespace
int World::intercept(const Missile &m, float begin, float end, float *firstHit) const {
  if (!managed || !hasWalls)
    return 0;
  const Point delta = m.b - m.a;
  const float start = heightAt(m.a.x, m.a.z) + (m.tower ? Missile::towerHeight : 1.48f);
  const float rise = heightAt(m.b.x, m.b.z) + 1.f - start;
  const float arc = Missile::arc(std::sqrt(delta.sq() + sq(rise)), (m.arrive - m.start) * tickSeconds);
  auto height = [&](float t) { return m.draw > 0 ? m.bowHeight(t) : start + rise * t + arc * t * (1 - t); };
  auto mid = m.a + delta * ((begin + end) * .5f);
  float radius = 1.4f + std::sqrt(delta.sq()) * (end - begin) * .5f;
  float first = end;
  int obstacle = 0;
  space.around(mid, radius, [&](int id) {
    const auto &wall = objects[id];
    if (!wall.alive() || !wall.raisedWall())
      return;
    Point facing = {std::sin(wall.angle), std::cos(wall.angle)};
    Point along = right(facing), offset = m.a - wall.p;
    float near = begin, far = first;
    if (!clip(dot(offset, along), dot(delta, along), .946f, near, far) ||
        !clip(dot(offset, facing), dot(delta, facing), .603f, near, far))
      return;
    float top = heightAt(wall.p.x, wall.p.z) + (wall.progress() > .84f ? 2.54f : 1.90f);
    if (std::min(height(near), height(far)) > top)
      return;
    first = near;
    obstacle = id;
  });
  if (firstHit && obstacle)
    *firstHit = first;
  return obstacle;
}

// A free shot sweeps a cylinder in each moving target's own frame. This
// catches a runner crossing the shaft between host ticks. A hit on cover
// or an ally stops the shot even though friendly fire is disabled.
bool World::arrowImpact(Missile &shot, float begin, float end, Community *host) {
  Point delta = shot.b - shot.a;
  float first = end;
  int hit = intercept(shot, begin, end, &first);
  auto board = practice::Contact::Miss;
  auto test = [&](int id) {
    const auto &v = objects[id];
    if (!v.active() || v.id == shot.from || v.kind == Kind::Wall || v.kind == Kind::Farm ||
        v.kind == Kind::Pasture || v.kind == Kind::Berries)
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
    float height = shot.bowHeight(t) - heightAt(v.p.x, v.p.z);
    float top = man ? eyeHeight(v) + .18f : v.kind == Kind::Rock || v.kind == Kind::Ore ? 1.08f : 4.5f;
    if (height > top) {
      const float last = begin + far * (end - begin);
      float lower = shot.bowHeight(last) - heightAt(v.p.x, v.p.z);
      if (lower > top)
        return;
      t += (last - t) * (height - top) / (height - lower);
    }
    if (height < 0 || t >= first)
      return;
    first = t;
    board = practice::Contact::Miss;
    hit = id;
  };
  space.around(shot.a + delta * ((begin + end) * .5f), 5.6f, test);
  for (int id : sources)
    test(id);
  // Preserve the final tangent, never the victim or the shooter's identity.
  // Only stable surfaces can retain the arrow after the missile expires.
  auto embed = [&](int surface) {
    Point p = shot.a + delta * first;
    const float vertical = shot.endHeight - shot.startHeight + shot.bowArc() * (1 - 2 * first);
    shafts.push_back({tick, surface, p, shot.bowHeight(first), std::atan2(delta.x, delta.z),
                      std::atan2(vertical, std::sqrt(delta.sq()))});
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
  if (victim.kind == Kind::Wall || board != practice::Contact::Miss)
    embed(hit);
  if (host && (board == practice::Contact::Straw || board == practice::Contact::Bull))
    host->feedback(objects[shot.from],
                   board == practice::Contact::Bull ? Result::Bullseye : Result::Target);
  if (enemy(shot.owner, victim.owner)) {
    int force =
        std::max(1, int(std::lround(damage(objects[shot.from], victim) * (.38f + .94f * shot.draw))));
    hits.push_back({shot.from, hit, force, false, true, shot.a});
  }
  return true;
}

void World::impacts(Community *host) {
  for (auto &shot : missiles) {
    if (shot.start >= tick)
      continue;
    float dt = 1.f / (shot.arrive - shot.start);
    if (shot.draw > 0) {
      if (arrowImpact(shot, (tick - shot.start - 1) * dt, (tick - shot.start) * dt, host))
        shot.arrive = tick;
      continue;
    }
    if (int wall = intercept(shot, (tick - shot.start - 1) * dt, (tick - shot.start) * dt)) {
      if (enemy(shot.owner, objects[wall].owner))
        hits.push_back({shot.from, wall, damage(objects[shot.from], objects[wall]), false});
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
}
} // namespace battle::rts
