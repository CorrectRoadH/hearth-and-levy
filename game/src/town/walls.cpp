#include "community.hpp"

namespace battle::rts {
using enum Kind;

bool TownView::reserved(Kind k, Point p) const {
  for (const auto &plan : plans) {
    float padding = k == Wall && plan.kind == Wall ? -.19f : .59f;
    float clearance = spec(k).radius + spec(plan.kind).radius + padding;
    for (int i = 0; i < plan.sections; ++i)
      if ((p - plan.at(i)).sq() < sq(clearance))
        return true;
  }
  return false;
}

// The preview and the authoritative town use the same section centres.
// Starting on the end of an owned wall extends it without buying that
// section twice. Leaving a short drag in place still builds one section.
Proposal TownView::wallLine(const World &w, int player, Point start, Point finish) const {
  Proposal line{Wall, start};
  if (distance(start, finish) < Proposal::spacing * .5f)
    return line;
  float nearest = 1.05f;
  bool extend = false;
  auto offer = [&](Point p) {
    auto d = distance(start, p);
    if (d < nearest) {
      nearest = d;
      line.site = p;
      extend = true;
    }
  };
  for (int id : w.structures) {
    const auto &b = w.objects[id];
    if (b.owner == player && b.alive() && b.kind == Wall)
      offer(b.p);
  }
  for (const auto &plan : plans)
    if (plan.kind == Wall)
      for (int i = 0; i < plan.sections; ++i)
        offer(plan.at(i));
  auto delta = finish - line.site;
  if (delta.sq() < .25f) {
    line.sections = 0;
    return line;
  }
  line.along = delta.unit();
  line.sections = 1 + int(std::round(distance(finish, line.site) / Proposal::spacing));
  if (extend) {
    line.site = line.at(1);
    --line.sections;
  }
  return line;
}

int Community::wallSection(int player, const Proposal &line, int i) {
  int id = project(player, Wall, line.at(i));
  if (id) {
    auto &b = w.objects[id];
    b.angle = b.lastAngle = std::atan2(-line.along.z, line.along.x);
  }
  return id;
}

std::string Community::fortify(int player, const Command &c) {
  if (!c.ids.empty() || c.target || c.value > 1 || !std::isfinite(c.end.x) || !std::isfinite(c.end.z) ||
      std::abs(c.end.x) > edge || std::abs(c.end.z) > edge)
    return "Choose a wall on the map.";
  auto &t = towns[player];
  const auto line = t.wallLine(w, player, c.p, c.end);
  if (line.sections <= 0 || line.sections > Proposal::maximum)
    return "Drag a wall of one to sixteen sections.";
  if (w.objects.size() + line.sections > maxObjects)
    return "Map object limit reached.";
  // Preflight every cell and the total price before placing the first
  // foundation. Consecutive centres have a fixed legal separation.
  for (int i = 0; i < line.sections; ++i) {
    auto p = line.at(i);
    if (!suitable(player, Wall, p) || t.reserved(Wall, p))
      return "The entire wall needs clear, visible ground.";
  }
  if (c.value) {
    if (t.plans.size() >= t.planLimit)
      return "Six plans are already waiting.";
    t.plans.push_back(line);
  } else {
    if (w.sides[player].stock[2] < line.stone())
      return "Short of stone. Submit a plan to gather it first.";
    for (int i = 0; i < line.sections; ++i)
      wallSection(player, line, i);
  }
  prices(player, t, nextProject(player, t));
  return {};
}
} // namespace battle::rts
