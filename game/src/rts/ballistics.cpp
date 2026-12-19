#include "world.hpp"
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
int World::intercept(const Missile &m, float begin, float end) const {
  if (!managed || !hasWalls)
    return 0;
  const Point delta = m.b - m.a;
  const float start = heightAt(m.a.x, m.a.z) + (m.tower ? Missile::towerHeight : 1.48f);
  const float rise = heightAt(m.b.x, m.b.z) + 1.f - start;
  const float arc = Missile::arc(std::sqrt(delta.sq() + sq(rise)), (m.arrive - m.start) * tickSeconds);
  auto height = [&](float t) { return start + rise * t + arc * t * (1 - t); };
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
  return obstacle;
}

void World::impacts() {
  for (auto &shot : missiles) {
    if (shot.start >= tick)
      continue;
    float dt = 1.f / (shot.arrive - shot.start);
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
      hits.push_back({shot.from, shot.target, shot.damage, false});
  }
  std::erase_if(missiles, [&](const auto &shot) { return shot.arrive <= tick; });
}
} // namespace battle::rts
