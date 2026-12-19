#include "community.hpp"

namespace battle::rts {
using enum Kind;

// An optional established settlement. Every building and deposit is an
// ordinary world object. Residents enter as civilians with a household, not
// combat units. The watch still has to contract, train, equip and pay them.
void World::frontier(int player) {
  auto &side = sides[player];
  Point centre = side.capital;
  Point forward = centre.x == 0 ? Point{0, -1} : Point{centre.x < 0 ? 1.f : -1.f, 0};
  Point across = right(forward);
  auto at = [&](float x, float z) { return centre + forward * x + across * z; };
  auto face = [&](Kind k, float x, float z, Point door) {
    auto &site = objects[spawn(k, player, at(x, z))];
    site.angle = site.lastAngle = std::atan2(door.x, door.z);
    return site.id;
  };
  // Alternate the forest and mining regions by seat, rotating the first
  // specialty with the map seed. Both sides depend on the other industry.
  const bool woodland = (Vision::cell(centre) / Vision::side + (centre.x < 0) + config.seed) % 2 == 0;
  side.stock = {220, woodland ? 260 : 126, 90, 420};
  side.ore = woodland ? 12 : 48;
  side.base = face(Town, 0, 0, forward);
  face(Barracks, 0, 9, across * -1.f);
  face(Range, 0, -9, across);
  face(Market, 9, -4.6f, forward * -1.f);
  face(Market, -8.6f, -4.7f, forward);
  face(Market, -8.6f, 4.7f, forward);
  face(Forge, 9, 4.6f, forward * -1.f);
  face(Depot, 17, 0, forward);
  for (int n = 0; n < 6; n++)
    face(Farm, -20.f + 8 * n, -24.f, across);

  int family = 0;
  auto home = [&](float x, float z, Point front, float spacing = .65f) {
    // A little setback variation along the lanes, retaining clear doors.
    float offset = (random(config.seed + family * 57) - .5f) * .52f;
    int id = face(family % 9 == 0 ? Hall : House, x + offset, z, front);
    for (int partner = 0; partner < 2; partner++) {
      auto p = objects[id].p + front * (objects[id].radius() + .88f) +
               right(front) * (partner ? -spacing : spacing);
      auto &adult = objects[spawn(Worker, player, p)];
      while (int(people::bodyFor(adult.appearance)) != partner)
        adult.appearance = hash(adult.appearance + 0x9e3779b9u);
      for (auto &item : adult.outfit.worn)
        item.fit = people::bodyFor(adult.appearance);
    }
    ++family;
  };
  // Leave a wider shared street between facing houses and stagger the
  // two pairs at each threshold. The inner row opens away from the markets.
  constexpr float lanes[]{-27.f, -20.35f, -14.3f};
  for (int row = 0; row < 3; ++row)
    for (int n = 0; n < 6; ++n)
      home(lanes[row], -15.75f + 6.3f * n, row ? forward * -1.f : forward, row ? 1.85f : .65f);
  for (float sign : {-1.f, 1.f}) {
    for (int n = 0; n < 6; n++)
      home(-8.1f + 5.92f * n, sign * 16.5f, across * -sign);
    home(17, sign * 9.4f, forward * -1.f);
  }
  for (float sign : {-1.f, 1.f}) {
    objects[spawn(Ore, -1, at(23.f, sign * 2.4f))].amount = woodland ? 10 : 310;
    objects[spawn(Rock, -1, at(24.f, sign * 10.f))].amount = 190;
    spawn(Berries, -1, at(26.f, sign * 15.3f));
  }
  for (int n = 0; n < (woodland ? 30 : 5); ++n) {
    float x = (woodland ? -22.f : -6.f) + 3.1f * (n % 15) + random(config.seed + n * 39) * .72f;
    float z = 22.4f + 3.45f * (n / 15) + random(config.seed + n * 89) * 1.35f;
    objects[spawn(Tree, -1, at(x, z))].amount = woodland ? 115 : 14;
  }
}
// A cut stand can yield a smaller second crop. No material enters an
// inventory until somebody contracts, fells and delivers the new timber.
void Community::growTimber() {
  std::erase_if(coppice, [&](const Stool &root) {
    const int id = root.tree;
    auto &tree = w.objects[id];
    if (tree.alive() || tree.kind != Tree)
      return true;
    // A foundation ends the rotation, even if demolished before maturity.
    for (int key : w.structures) {
      const auto &b = w.objects[key];
      if (b.alive() && Stool::overlaps(tree, b.p, b.radius()))
        return true;
    }
    if (w.tick < root.mature)
      return false;
    for (int key : w.actors) {
      const auto &u = w.objects[key];
      if (u.active() && Stool::overlaps(tree, u.p, u.radius()))
        return false;
    }
    tree.hp = tree.maxHp;
    tree.killed = -1;
    tree.amount = 24;
    w.sources.insert(std::ranges::lower_bound(w.sources, id), id);
    w.changed = true;
    return true;
  });
}
} // namespace battle::rts
