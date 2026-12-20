#include "community.hpp"
#include "layout.hpp"
#include "scouts.hpp"
#include <bit>

namespace battle::rts {
using enum Kind;

uint64_t ScoutRun::digest(uint64_t value) const {
  auto put = [&](auto n) { value = (value ^ uint64_t(n)) * 1099511628211ull; };
  auto point = [&](Point p) {
    put(std::bit_cast<uint32_t>(p.x));
    put(std::bit_cast<uint32_t>(p.z));
  };
  put(nextTrip);
  put(trips);
  put(ticket);
  put(turnBy);
  put(lastProgress);
  put(runUntil);
  put(waypoint);
  put(rank);
  put(returning);
  put(distant);
  point(lastStep);
  put(road.size());
  for (Point p : road)
    point(p);
  point(notes.point);
  put(notes.observed);
  put(notes.returned);
  put(notes.resident);
  put(notes.hostiles);
  put(notes.site);
  put(notes.owner);
  put(notes.turnedBack);
  return value;
}

namespace {
constexpr int day = Community::day;

// The same public, curved caravan roads that are painted through the fog.
// No query into the layout, owners or buildings of a distant town.
std::vector<Point> approach(const std::vector<Lane> &lanes, Point centre) {
  std::vector<Point> road;
  Point next = District(centre).at(3.f, .84f);
  for (const auto &lane : lanes) {
    if ((next - lane.a).sq() > .001f)
      continue;
    next = lane.b;
    if (next.sq() < .001f) {
      road.push_back({});
      break;
    }
    if (road.empty() || distance(road.back(), next) >= 13.f)
      road.push_back(next);
  }
  return road;
}

// Rotate between a local survey and the other public starts. A local
// survey tries a new stretch of ground before revisiting a known one.
std::vector<Point> journey(const World &w, int player, int trips, bool distant) {
  const auto lanes = highways(w.config);
  const auto capital = w.sides[player].capital;
  auto road = approach(lanes, capital);
  if (road.empty())
    return {};
  if (distant) {
    auto regions = w.config.startingRegions();
    int n = w.config.count();
    if (n < 2)
      return {};
    auto last = std::remove(regions.begin(), regions.begin() + n, capital);
    if (last == regions.begin() + n)
      return {};
    auto destination = regions[(trips / 2) % (n - 1)];
    auto other = approach(lanes, destination);
    if (other.empty())
      return {};
    for (auto it = other.rbegin() + 1; it != other.rend(); ++it)
      if (distance(*it, road.back()) > 4.f)
        road.push_back(*it);
  } else {
    const District d(capital);
    const std::array<Point, 4> stops{d.at(41.f, 12.f), d.at(46.f, -13.f), d.at(53.f, 0), d.at(35.f, 29.f)};
    auto target = stops[trips % stops.size()];
    int best = -1;
    for (size_t i = 0; i < stops.size(); ++i) {
      auto p = stops[(i + trips) % stops.size()];
      int unexplored = 0;
      for (Point offset : {Point{}, d.forward * 9.f, d.side * 9.f, d.side * -9.f})
        unexplored += !w.sight[player].at(p + offset);
      if (unexplored > best) {
        best = unexplored;
        target = p;
      }
    }
    while (road.size() > 1 && distance(road.back(), capital) > 31.f)
      road.pop_back();
    road.push_back(target);
  }
  return road;
}

bool freeToLeave(const TownView &t, const Resident &r, const Object &u, int now) {
  const auto &home = t.families[r.family];
  // Only extend a freely chosen walk just as it begins. Never redirect
  // work, reserve a watch member, or supersede time off ordered by a player.
  return r.job == Job::Explore && r.agreement.personal() && now - r.agreement.begin <= tickRate &&
         r.choice == Job::Auto && r.preference == Job::Auto && !r.freeUntil && !r.manualUntil &&
         !r.directed && !r.equipping && r.fieldRole == FieldRole::None &&
         !r.visit.active() && !r.fitting && r.post.duty == Duty::None && r.id != t.market.office.resident &&
         r.id != t.errand.resident && r.id != t.leader.resident && u.kind == Worker && u.active() &&
         !u.controlled() && !u.load && !u.enemy && u.order.task == Task::Move && u.pending.empty() &&
         u.hp == u.maxHp && home.house && !home.hunger && !home.cold && !home.civic.duty &&
         home.memory <= 25 && home.pantry >= 2;
}

std::string message(const ScoutReport &report) {
  if (report.hostiles)
    return "Scout saw " + std::to_string(report.hostiles) +
           (report.hostiles == 1 ? " enemy soldier." : " enemy soldiers.");
  if (report.turnedBack && report.site == Count)
    return "Scout came under fire on the road.";
  switch (report.site) {
  case Camp: return "Scout located an outlaw camp.";
  case Post: return "Scout reached a trading post.";
  case Ore: return "Scout found an ore seam beyond town.";
  case Tree: return "Scout found woodland beyond town.";
  case Berries: return "Scout found wild berries beyond town.";
  case Rock: return "Scout found a stone outcrop beyond town.";
  case Tower: return "Scout turned back at a rival watchtower.";
  case Market: return "Scout sighted a rival market.";
  case Depot: return "Scout sighted a rival storehouse.";
  case Town: return "Scout sighted a rival town centre.";
  case Gate: return "Scout located a rival gate.";
  case Wall: case Palisade: return "Scout located a fortified approach.";
  default: return "Scout surveyed the road beyond town.";
  }
}
} // namespace

void Community::scoutTown(int player, TownView &t) {
  auto &run = scouts[player];
  const auto &side = w.sides[player];
  if (!run.ticket) {
    if (w.tick % tickRate || w.tick < day || w.tick < run.nextTrip || hour(w.tick) > 10 ||
        hour(w.tick) < 6 || !w.config.fog || w.config.muster || t.adults.size() < 8 ||
        !w.valid(side.base) || !w.objects[side.base].complete() || t.watch.alert(w.tick) ||
        t.war.mobilising() || t.war.active() || side.stock[0] < int(t.adults.size()) / 2 ||
        !t.plans.empty() || std::ranges::any_of(t.bonus, [](int n){ return n > 0; }))
      return;
    const bool patrol = run.trips % 2 && t.adults.size() >= 12 &&
                        (w.config.slots[player].delegated() || t.war.policy == WarPolicy::Delegate);
    Resident *volunteer = nullptr;
    int best = -1;
    for (auto &r : t.adults)
      if (freeToLeave(t, r, w.objects[r.id], w.tick)) {
        // A long trip needs an extra day of provisions at home. Give a
        // prepared volunteer a chance before settling for a local walk.
        bool supplied = t.families[r.family].pantry >= 3;
        if (patrol && !supplied && hour(w.tick) < 9)
          continue;
        int score = r.skills.level(Job::Explore) + (patrol && supplied ? 100 : 0);
        if (score > best) {
          best = score;
          volunteer = &r;
        }
      }
    // The same priorities as private aspirations. An unguarded town can
    // still have short outings without sending a worker away for the day.
    if (!volunteer || !t.watchReport(w,player).soldiers())
      return;
    auto &r = *volunteer;
    auto &u = w.objects[r.id];
    bool distant = patrol && t.families[r.family].pantry >= 3;
    auto road = journey(w, player, run.trips, distant);
    if (road.size() < 2)
      return;
    run.road = std::move(road);
    run.distant = distant;
    run.ticket = r.agreement.ticket;
    run.notes.resident = r.id;
    run.turnBy = w.tick + (distant ? 2 * day : tickRate * 55);
    r.agreement.due = run.turnBy + (distant ? day : tickRate * 65);
    run.lastProgress = w.tick;
    run.lastStep = u.p;
    ++run.trips;
    w.issue(u, {Task::Move, 0, run.road.front()});
    return;
  }
  auto finish = [&] {
    if (w.valid(run.notes.resident))
      w.objects[run.notes.resident].recon = false;
    const int rest = (run.notes.turnedBack || run.distant) ? 2 * day : day;
    run = ScoutRun{w.tick + rest, run.trips};
  };
  auto *resident = t.find(run.notes.resident);
  if (!resident || !run.assigned(resident->id, resident->agreement.ticket)) {
    finish();
    return;
  }
  auto &r = *resident;
  auto &u = w.objects[r.id];
  if (r.job != Job::Explore || !r.agreement.personal() || r.manualUntil || r.post.duty != Duty::None ||
      r.directed || r.equipping || r.fieldRole != FieldRole::None || r.choice != Job::Auto || r.freeUntil ||
      u.controlled() || !u.active() || !u.pending.empty() ||
      (u.order.task != Task::Move && u.order.task != Task::Idle)) {
    finish();
    return;
  }
  if (w.tick % 4)
    return;
  if (run.returning && distance(side.capital, u.p) <= 12.f && w.valid(side.base)) {
    const bool delivered = run.notes.observed > 0;
    if (delivered) {
      run.notes.returned = w.tick;
      t.survey = run.notes;
      t.log(w.tick, r, Entry::Scouted, resource(t.survey.site) ? material(t.survey.site) : Resource::Food, 0);
      w.notify(player, message(t.survey), t.survey.point);
    }
    settle(r, u, delivered);
    finish();
    return;
  }
  if (distance(u.p, run.lastStep) > 1.f) {
    run.lastStep = u.p;
    run.lastProgress = w.tick;
  }
  const bool stuck = w.tick - run.lastProgress > tickRate * 8;
  if (w.tick >= r.agreement.due || (run.returning && stuck)) {
    settle(r, u, false);
    finish();
    return;
  }

  // Only the observing rival hears about an intruder. The scout gains no
  // knowledge of who spotted them or how far that town's sight extends.
  if (run.distant && !u.recon)
    for (int observer = 0; observer < players; ++observer)
      if (w.enemy(player, observer) && w.config.slots[observer].active() &&
          w.visible(observer, u) && w.nearTown(observer, u.p)) {
        u.recon = true;
        w.notify(observer, "A rival scout was seen near town.", u.p);
        break;
      }

  const bool dark = hour(w.tick) < 6 || hour(w.tick) >= 21;
  const float reach = dark ? 7.8f : 12.f;
  int hostiles = 0, rank = 0;
  const Object *site = nullptr, *patrol = nullptr;
  auto inspect = [&](int id) {
    const auto &o = w.objects[id];
    if (!o.active() || distance(u.p, o.p) > reach || w.sight[player].at(o.p) != 2 || !w.visible(player, o))
      return;
    int value = 0;
    if (w.enemy(player, o.owner)) {
      if (o.armedThreat() && !w.safeConduct(player,o)) {
        ++hostiles;
        patrol = &o;
      } else if (o.complete()) {
        if (store(o.kind) || o.kind == Market || o.kind == Camp)
          value = 22;
        else if (fortification(o.kind) || o.kind == Tower)
          value = o.kind == Tower ? 24 : o.kind == Gate ? 21 : 20;
      }
    } else if (o.owner == -1 && distance(o.p, side.capital) > 30.f) {
      if (t.survey.returned && t.survey.site == o.kind && distance(t.survey.point, o.p) < 3.f)
        return;
      if (o.kind == Post)
        value = 6;
      else if (resource(o.kind) && o.kind != Farm && o.amount > 0)
        value = (o.kind == Ore ? 5 : o.kind == Rock ? 4 : 3) + (t.market.wanted[material(o.kind)] ? 5 : 0);
    }
    if (value > rank) {
      rank = value;
      site = &o;
    }
  };
  w.space.around(u.p, reach, inspect);
  if (!run.returning)
    w.space.terrainAround(u.p, reach, inspect);
  const bool alarm = t.watch.alert(w.tick) || t.war.threatened();
  const bool recall = run.distant && ((!w.config.slots[player].delegated() && t.war.policy != WarPolicy::Delegate) ||
                                     t.war.mobilising() || t.war.active());
  const bool hit = u.hurt >= 0 && w.tick - u.hurt < tickRate;
  const bool danger = hit || hostiles || (site && site->kind == Tower);
  if (hostiles && rank < 20)
    site = nullptr;
  if (hostiles)
    rank = 30 + hostiles;
  else if (hit && rank < 20) {
    // An arrow from beyond sight identifies a dangerous stretch of road,
    // without identifying the shooter or disclosing their position.
    rank = 19;
    site = nullptr;
  }
  if (!rank && !run.returning && distance(u.p, side.capital) > 30.f)
    rank = 1;
  if (rank && (rank > run.rank || (rank == 1 && run.rank == 1))) {
    run.rank = rank;
    auto &note = run.notes;
    note.observed = w.tick;
    note.point = site ? site->p : patrol ? patrol->p : u.p;
    note.site = site ? site->kind : Count;
    note.owner = site ? site->owner : patrol ? patrol->owner : -1;
    note.hostiles = hostiles;
  }
  if (danger) {
    run.notes.turnedBack = true;
    run.runUntil = w.tick + 5 * tickRate;
  }
  const bool reached = distance(u.p, run.road[run.waypoint]) < 1.5f || u.order.task == Task::Idle;
  bool redirect = reached;
  if (!run.returning && (danger || alarm || recall || stuck || w.tick >= run.turnBy || rank >= 20 ||
                         t.families[r.family].hunger || (reached && run.waypoint + 1 == int(run.road.size())))) {
    run.returning = true;
    if (run.distant)
      r.agreement.due = w.tick + 2 * day;
    run.lastStep = u.p;
    run.lastProgress = w.tick;
    run.waypoint = std::max(0, run.waypoint - 1);
    redirect = true;
  } else if (reached)
    run.waypoint += run.returning ? -1 : 1;
  if (redirect) {
    run.waypoint = std::max(0, run.waypoint);
    w.issue(u, {Task::Move, 0, run.road[run.waypoint]});
  }
  u.urgent = w.tick < run.runUntil || alarm;
}
} // namespace battle::rts
