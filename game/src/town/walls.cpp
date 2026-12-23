#include "community.hpp"

namespace battle::rts {
using enum Kind;

bool TownView::reserved(Kind k, Point p) const {
  for (const auto &plan : plans) {
    float padding = siteGap(k, plan.kind);
    float clearance = spec(k).radius + spec(plan.kind).radius + padding;
    for (int i = 0; i < plan.sections; ++i)
      if ((p - plan.at(i)).sq() < sq(clearance))
        return true;
  }
  return false;
}

namespace {
// Only the town's own buildings and commitments are snapping targets.
// A gate takes up two bays, so its hinge posts sit between bay centres.
template<class F>
void anchors(const TownView &t, const World &w, int player, F visit) {
  for (int id : w.structures) {
    const auto &b = w.objects[id];
    if (b.owner == player && b.alive() && fortification(b.kind))
      visit(b.kind, b.p, Point{steady::cos(b.angle), -steady::sin(b.angle)});
  }
  for (const auto &plan : t.plans)
    if (fortification(plan.kind))
      for (int i = 0; i < plan.sections; ++i)
        visit(plan.kind, plan.at(i), plan.along);
}
}

Proposal TownView::gateSite(const World &w, int player, Point near) const {
  const auto away = near - w.sides[player].capital;
  Proposal gate{Gate, near};
  if (away.sq() > .01f)
    gate.along = right(away.unit());
  float best = sq(1.29f);
  anchors(*this, w, player, [&](Kind kind, Point p, Point along) {
    if (!barrier(kind))
      return;
    for (int side : {-1, 1}) {
      auto centre = p + along * (side * Proposal::spacing * 1.5f);
      float d = (centre - near).sq();
      if (d < best) {
        gate.site = centre;
        gate.along = dot(right(away), along) < 0 ? along * -1.f : along;
        best = d;
      }
    }
  });
  return gate;
}

// The preview and the authoritative town use the same section centres.
// Starting on the end of an owned wall extends it without buying that
// section twice. Leaving a short drag in place still builds one section.
Proposal TownView::wallLine(const World &w, int player, Point start, Point finish, Kind material) const {
  Proposal line{material, start};
  if (distance(start, finish) < Proposal::spacing * .5f)
    return line;
  struct End {
    Point at{};
    float nearest = 2.f;
    bool snapped = false;
    void offer(Kind kind, Point p, Point along, Point cursor, Point other) {
      float d = distance(cursor, p);
      if (d >= nearest || d > (kind == Gate ? Proposal::spacing : 1.05f))
        return;
      nearest = d;
      snapped = true;
      at = p;
      if (kind == Gate)
        at = p + along * (Proposal::spacing * (dot(other - p, along) > 0 ? .5f : -.5f));
    }
  };
  End from{start}, to{finish};
  auto offer = [&](Kind kind, Point p, Point along) {
    from.offer(kind, p, along, start, finish);
    to.offer(kind, p, along, finish, start);
  };
  anchors(*this, w, player, offer);
  auto delta = to.at - from.at;
  if (delta.sq() < .25f) {
    line.sections = 0;
    return line;
  }
  line.along = delta.unit();
  int bays = int(std::round(distance(from.at, to.at) / Proposal::spacing));
  line.sections = std::max(0, 1 + bays - int(from.snapped) - int(to.snapped));
  if (from.snapped)
    line.site = from.at + line.along * Proposal::spacing;
  else if (to.snapped)
    line.site = to.at - line.along * (Proposal::spacing * bays);
  return line;
}

int Community::wallSection(int player, const Proposal &line, int i) {
  int id = project(player, line.kind, line.at(i));
  if (id) {
    auto &b = w.objects[id];
    b.angle = b.lastAngle = steady::atan2(-line.along.z, line.along.x);
  }
  return id;
}

// The watch can order the doors barred only after a sighting or a hit.
// Never slam a gate through a cart or use it to displace a breaching party.
void Community::secureGates() {
  for (int id : w.structures) {
    auto &gate = w.objects[id];
    if (gate.kind != Gate || !gate.alive() || !gate.complete())
      continue;
    gate.previousGate = gate.gate;
    const auto &orders = towns[gate.owner].watch;
    if (orders.alert(w.tick)) {
      if (gate.gate == Object::gateTicks)
        continue;
      if (gate.gateOpen()) {
        bool occupied = false;
        for (int other : w.actors) {
          const auto &u = w.objects[other];
          if (u.active() && (u.p - gate.p).sq() < sq(gate.radius() + u.radius() + .12f)) {
            occupied = true;
            break;
          }
        }
        if (occupied)
          continue;
        w.changed = true;
      }
      ++gate.gate;
    } else if (gate.gate > 0) {
      --gate.gate;
      if (gate.gateOpen())
        w.changed = true;
    }
    if (gate.previousGate != gate.gate)
      std::erase_if(w.shafts, [id](const EmbeddedArrow &arrow) { return arrow.surface == id; });
  }
}

std::string Community::fortify(int player, const Command &c) {
  if (!c.ids.empty() || (c.target && c.target != int(Wall) && c.target != int(Palisade)) ||
      c.value > 1 || !std::isfinite(c.end.x) || !std::isfinite(c.end.z) ||
      std::abs(c.end.x) > edge || std::abs(c.end.z) > edge)
    return "Choose a wall on the map.";
  auto &t = towns[player];
  const Kind kind = c.target ? Kind(c.target) : Wall;
  const auto line = t.wallLine(w, player, c.p, c.end, kind);
  if (line.sections <= 0 || line.sections > Proposal::maximum)
    return "Drag a wall of one to sixteen sections.";
  if (w.objects.size() + line.sections > maxObjects)
    return "Map object limit reached.";
  // Preflight every cell and the total price before placing the first
  // foundation. Consecutive centres have a fixed legal separation.
  for (int i = 0; i < line.sections; ++i) {
    auto p = line.at(i);
    if (!suitable(player, kind, p) || t.reserved(kind, p))
      return "The entire wall needs clear, visible ground.";
  }
  if (c.value) {
    if (t.plans.size() >= t.planLimit)
      return "Six plans are already waiting.";
    t.plans.push_back(line);
  } else {
    if (!w.sides[player].canPay(line.cost()))
      return kind == Palisade ? "Short of wood. Submit a plan to gather it first."
                              : "Short of stone. Submit a plan to gather it first.";
    for (int i = 0; i < line.sections; ++i)
      wallSection(player, line, i);
  }
  prices(player, t, nextProject(player, t));
  return {};
}
} // namespace battle::rts
