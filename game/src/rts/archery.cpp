#include "archery.hpp"
#include "terrain.hpp"

namespace battle::rts::practice {
Contact intersect(const Missile &shot, const Object &range, float begin, float &end) {
  // Sweep in the yard's own frame. A practice arrow can pass through an
  // open bay or above the fence, regardless of the placement heading.
  const Point normal = drive::forward(range.angle), side = right(normal);
  const Point a = shot.a - range.p, delta = shot.b - shot.a;
  const float x = dot(side, a), z = dot(normal, a), dx = dot(side, delta), dz = dot(normal, delta);
  const float floor = heightAt(range.p.x, range.p.z);
  Contact hit = Contact::Miss;
  auto plane = [&](float origin, float slope, float position, auto check) {
    if (std::abs(slope) < .00001f)
      return;
    float t = (position - origin) / slope;
    if (t < begin || t > end)
      return;
    const float height = shot.bowHeight(t) - floor;
    if (height < 0)
      return;
    auto at = check(t, height);
    if (at != Contact::Miss) {
      hit = at;
      end = t;
    }
  };
  plane(z, dz, dz < 0 ? face : -1.215f, [&](float t, float height) {
    float offset = x + dx * t;
    float col = std::clamp(std::round(offset / spacing), -1.f, 1.f);
    float r = sq(offset - col * spacing) + sq(height - centre);
    if (r > sq(radius))
      return Contact::Miss;
    if (dz >= 0)
      return Contact::Cover;
    return r <= sq(bull) ? Contact::Bull : Contact::Straw;
  });
  // Rails and stakes. Openings above, below and between the rails are real.
  auto fence = [](float offset, float half, float h, float height, int bays) {
    if (std::abs(offset) > half + .06f)
      return Contact::Miss;
    const float bay = 2 * half / bays;
    const bool post = std::abs(std::remainder(offset + half, bay)) <= .059f && height < h + .024f;
    const bool rail = std::abs(height - .318f * h) < .056f || std::abs(height - .76f * h) < .056f;
    return post || rail ? Contact::Cover : Contact::Miss;
  };
  plane(z, dz, -1.996f, [&](float t, float h) { return fence(x + dx * t, 2.2825f, 1.186f, h, 6); });
  for (float s : {-1.f, 1.f})
    plane(x, dx, s * 2.292f,
          [&](float t, float h) { return fence(z + dz * t + .116f, 1.9245f, .94f, h, 4); });
  // The timber shed on the left has two open sides and four uprights.
  for (float row : {.963f, 1.899f}) {
    plane(z, dz, row, [&](float t, float height) {
      const float at = x + t * dx;
      const bool post = std::abs(at + 2.138f) < .044f || std::abs(at + .714f) < .044f;
      const bool stores = height < .82f && at > -2.14f && at < -.72f;
      const bool roof = height > 2.15f && height < 2.545f && at > -2.25f && at < -.563f;
      return (post && height < 2.286f) || stores || roof ? Contact::Cover : Contact::Miss;
    });
  }
  return hit;
}
} // namespace battle::rts::practice
