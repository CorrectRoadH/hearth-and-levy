#include "community.hpp"
#include <utility>

namespace battle::rts {
namespace {
// Use the public starting regions, including the third town's southern
// approach. A larger ring keeps diagonal battle lines out of bow range.
Point lane(const World &w, int player) {
  int count = w.config.count();
  float radius = count == 2 ? 16.f : count == 3 ? 18.f : 20.f;
  return w.sides[player].capital.unit() * radius;
}

// A clear centre alone can put half a line inside a deposit. Sample the
// footprint of the ranks, preferring the nearest clear, reachable ground
// on the home side. The actual slot assignment still belongs to World::apply.
std::optional<Point> assembly(World &w, int player, Point from) {
  Point centre = lane(w, player), outward = centre.unit(), across = right(outward);
  std::optional<Point> best;
  std::pair<int, int> score{};
  Route route;
  // Widen the search only if a nearer line still crosses an obstruction.
  for (int back = 0; back <= 6; ++back) {
    if (best && !score.first && score.second <= back * back)
      break;
    for (int offset = -back; offset <= back; ++offset) {
      Point p = centre + outward * float(back) + across * float(offset);
      if (!w.nav.clear(p) || w.nav.separated(from, p))
        continue;
      int blocked = 0;
      for (int row = -2; row <= 2; ++row)
        for (int col = -6; col <= 6; ++col)
          blocked += !w.nav.clear(p + outward * float(row) + across * float(col));
      std::pair cost{blocked, back * back + offset * offset};
      if ((!best || cost < score) && w.nav.find(from, p, route)) {
        best = p;
        score = cost;
      }
    }
  }
  return best;
}

Command column(const World &w, const TownView &town) {
  Command order{Verb::Go};
  int guards = 0, archers = 0;
  for (const auto &r : town.adults) {
    const auto &u = w.objects[r.id];
    if ((u.kind != Kind::Guard && u.kind != Kind::Bowman) || !u.active() || u.controlled() ||
        u.enemy || u.load || u.order.passage >= 0 || u.hp * 2 < u.maxHp || !r.nextPay || r.unpaidSince ||
        r.manualUntil || r.visit.active() || r.agreement.active() || r.fitting || town.committed(r) ||
        (town.errand.active() && town.errand.resident == r.id) ||
        (r.post.duty != Duty::Patrol && r.post.duty != Duty::None))
      continue;
    // Leave the home watch on its existing patrol routes.
    if (u.kind == Kind::Guard ? ++guards <= 2 : ++archers <= 1)
      continue;
    order.ids.push_back(r.id);
  }
  return order;
}
} // namespace

void Community::openMuster() {
  if (!w.config.muster || w.config.map != Map::Frontier || w.tick)
    return;
  MusterOpening opening;
  while (!w.finished() && w.tick < musterTicks)
    stepMuster(opening);
}

// Both new games and saved towns can run the opening in short slices. The
// opening orders stay in this temporary state only until the troops arrive.
void Community::stepMuster(MusterOpening &opening) {
  // These orders are private to world generation. Receiving a packet at
  // the opening tick must never give a Hero seat civic spending rights.
  auto muster=[&](int player,const Command& order){return applyOrder(player,order,true);};
  auto &march = opening.march;
  if (w.tick == 0) {
    for (int i = 0; i < players; ++i) {
      const auto &slot = w.config.slots[i];
      if (!slot.active())
        continue;
      // Muster must still open at the advertised hour. The outermost
      // homes are 36 m from the square. Budget their march at the
      // slower archer's pace, plus time to turn through the streets.
      const float route = distance(w.sides[i].capital, lane(w, i)) + 36.f;
      const int marchSeconds = 4 + int(std::ceil(route / spec(Kind::Bowman).speed));
      opening.departure = std::min(opening.departure, musterTicks - marchSeconds * tickRate);
      if (slot.delegated())
        muster(i, {Verb::War, int(WarOrder::Consult)});
      muster(i, {Verb::WatchPlan, int(WatchRule::Guards), 42});
      muster(i, {Verb::WatchPlan, int(WatchRule::Archers), 18});
      muster(i, {Verb::Reserve, int(Resource::Sword), 8});
    }
  }
  // Keep the real clock. Births, contracts, wear, payroll and crop maturity
  // all carry over to the first playable turn.
  step();
  if (w.tick == opening.departure) {
    for (int i = 0; i < players; ++i) {
      if (w.sides[i].defeated >= 0)
        continue;
      auto &order = march[i];
      order = column(w, towns[i]);
      if (order.ids.empty())
        continue;
      auto ground = assembly(w, i, w.objects[order.ids.front()].p);
      if (!ground) {
        order.ids.clear();
        continue;
      }
      order.p = *ground;
      muster(i, {Verb::Formation, int(Formation::Line)});
      if (!muster(i, order).empty())
        order.ids.clear();
      else for (int id : order.ids) {
        w.objects[id].urgent = true;
        auto &duty = *towns[i].find(id);
        // Hold early arrivals in formation while the rear ranks close.
        duty.manualUntil = std::max(duty.manualUntil, musterTicks + 1);
      }
    }
  }
  if (w.tick != musterTicks)
    return;
  for (int i = 0; i < players; ++i) {
    if (w.sides[i].defeated >= 0)
      continue;
    Command ready{Verb::Hold}, release{Verb::Stop};
    if (w.config.slots[i].delegated()) {
      muster(i, {Verb::War, int(WarOrder::Delegate)});
      // Advance on a rival's public approach, never a hidden army or actor.
      float nearest = 1e9f;
      for (int j = 0; j < players; ++j) {
        if (w.sides[j].defeated >= 0 || !w.enemy(i, j))
          continue;
        float d = (lane(w, i) - lane(w, j)).sq();
        // On the three-town map the southern approach is equidistant.
        // Favour the later (eastern) rival, who already marches west.
        if (d <= nearest) {
          nearest = d;
          ready.verb = Verb::AttackMove;
          ready.p = lane(w, j);
        }
      }
    }
    for (int id : march[i].ids) {
      const auto *r = towns[i].find(id);
      const auto &u = w.objects[id];
      if (!r || r->post.duty != Duty::Field || !u.active())
        continue;
      // A missed wage or a delayed march should not leave a soldier frozen
      // halfway home or drag the player's initial selection away from camp.
      if (r->unpaidSince || distance(u.p, march[i].p) > 9.f)
        release.ids.push_back(id);
      else
        ready.ids.push_back(id);
    }
    if (!release.ids.empty())
      muster(i, release);
    if (!ready.ids.empty())
      muster(i, ready);
  }
  beginHeroes();
}
} // namespace battle::rts
