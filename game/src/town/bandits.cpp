#include "bandits.hpp"
#include "community.hpp"
#include "layout.hpp"
#include "rts/hydrology.hpp"
#include <bit>

namespace battle::rts {
using enum Kind;
uint64_t Bandits::digest(uint64_t sum) const {
  auto put = [&](auto n) { sum = (sum ^ uint64_t(n)) * 1099511628211ull; };
  auto point = [&](Point p) {
    put(std::bit_cast<uint32_t>(p.x));
    put(std::bit_cast<uint32_t>(p.z));
  };
  for (const auto &band : groups) {
    point(band.site);
    point(band.road);
    point(band.objective);
    put(band.camp);
    put(band.nextRaid);
    put(band.returnBy);
    put(band.nextSearch);
    put(band.route);
    put(band.searched);
    for (int count : band.loot.amounts)
      put(count);
    put(band.people.size());
    for (const auto &m : band.people) {
      put(m.person.id);
      put(m.person.pocket);
      put(m.person.equipped.pieces.weapon);
      put(m.person.equipped.pieces.coat);
      put(m.person.equipped.pieces.shield);
      put(m.person.equipped.borrowed);
      put(m.origin);
      put(m.joined);
      put(m.restUntil);
      put(m.retreatUntil);
      put(m.taking);
      put(m.arrived);
      for (int count : m.person.possessions.amounts)
        put(count);
    }
  }
  return sum;
}

void Community::outlaw(Resident person) {
  auto &u = w.objects[person.id];
  const int origin = u.owner;
  auto &band = bands.groups[origin];
  if (band.people.empty() && !w.valid(band.camp)) {
    band = {};
    const District town(w.sides[origin].capital);
    const Point verge = town.at(53, 0);
    band.road = verge;
    float nearest = 1.e6f;
    for (const auto &lane : highways(w.config)) {
      if (lane.gap2(verge) >= nearest)
        continue;
      nearest = lane.gap2(verge);
      band.road = lane.closest(verge);
    }
    band.site = band.road + town.side * 9.f;
  }
  --w.sides[origin].population;
  u.owner = origin + players;
  ++w.sides[u.owner].population;
  u.home = u.source = u.travelBonus = 0;
  u.recon = u.levy = false;
  u.tradePartner = -1;
  band.people.push_back({std::move(person), origin, w.tick});
  w.issue(u, {Task::Move, 0, band.road});
  u.order.passage = int8_t(origin);
}

// Cargo was already removed from its owner's books at dispatch. Settle
// the loss exactly once before putting the physical load on the victor.
void Community::outlawLoot(Object &thief, Object &victim) {
  if (thief.load || !victim.load || victim.owner < 0 || distance(thief.p, victim.p) > 3.f)
    return;
  const int units = victim.load;
  const auto item = victim.cargo;
  if (bandit(victim.owner))
    victim.load = 0;
  else {
    auto *resident = towns[victim.owner].find(victim.id);
    if (!resident || !resident->agreement.active())
      return;
    cancel(*resident, victim, true);
  }
  thief.cargo = item;
  thief.load = units;
}

void Community::outlawWork(Object &u) {
  if (!w.valid(u.order.target)) {
    w.issue(u, {});
    return;
  }
  auto &site = w.objects[u.order.target];
  if (u.order.task == Task::Build && site.kind == Camp && site.owner == u.owner) {
    w.construct(u);
    return;
  }
  if (u.order.task != Task::Gather || site.kind != Tree || !site.amount || site.owner >= 0) {
    w.issue(u, {});
    return;
  }
  if (!w.approach(u, site, .394f) || ++u.work < 9)
    return;
  u.work = 0;
  u.cargo = Resource::Wood;
  ++u.load;
  if (!--site.amount) {
    site.hp = 0;
    site.killed = w.tick;
    w.changed = true;
    w.effect(Effect::Dust, site);
    if (w.config.map == Map::Frontier)
      coppice.push_back({site.id, w.tick + 3 * day + int(hash(w.config.seed + site.id * 57u) % day)});
  }
  if (!site.amount || u.load >= spec(Camp).cost[1])
    w.issue(u, {});
}

namespace {
// A stranger knows the public roads and the town they left. They still
// have to walk out and find a suitable clearing before pitching a camp.
std::optional<Point> clearing(const World &w, const Object &builder, Point road) {
  const float radius = spec(Camp).radius;
  const auto lanes = highways(w.config);
  float angle = steady::atan2(builder.p.x - road.x, builder.p.z - road.z);
  for (int i = 0; i < 16; ++i) {
    const float a = angle + (i % 2 ? 1 : -1) * ((i + 1) / 2) * (pi / 8);
    const Point p = builder.p + Point{steady::sin(a), steady::cos(a)} * (radius + 1.38f);
    if (clampToMap(p, radius + 1) != p || !w.nav.clear(p) || !landPassage(w.config, p, radius) ||
        onBridge(w.config, p) || w.sight[builder.owner].at(p) != 2)
      continue;
    if (std::ranges::any_of(lanes, [&](const Lane &lane) {
          return lane.gap2(p) < sq(radius + lane.width + .17f);
        }))
      continue;
    bool occupied = false;
    for (const auto &o : w.objects) {
      if (!o.id || !o.active() || (o.p - p).sq() > sq(radius + o.radius() + .56f))
        continue;
      occupied = true;
      break;
    }
    if (!occupied)
      return p;
  }
  return {};
}

void planRaid(const World &w, Bandits::Band &band) {
  constexpr int day = Community::day;
  if (band.returnBy > w.tick)
    return;
  if (band.returnBy) {
    band.returnBy = 0;
    band.nextRaid = w.tick + day;
    for (auto &m : band.people)
      m.retreatUntil = w.tick + tickRate * 12;
  }
  if (!band.nextRaid) {
    band.nextRaid = w.tick + (band.people.size() == 1 ? day / 2 : day / 4);
    return;
  }
  if (band.nextRaid > w.tick)
    return;
  // Initial forays follow the old road home. Rotate across every public
  // starting region, with no knowledge of occupancy, stock or force size.
  auto regions = w.config.startingRegions();
  const int count = w.config.count();
  std::stable_sort(regions.begin(), regions.begin() + count, [&](Point a, Point b) {
    return (a - band.site).sq() < (b - band.site).sq();
  });
  band.objective = regions[band.route++ % count];
  band.returnBy = w.tick + tickRate * (35 + int(distance(band.site, band.objective) * .88f));
}
} // namespace

std::optional<Point> Community::campSite(const Object& builder,Point road)const {
  return clearing(w,builder,road);
}

void Community::banditTurn() {
  if (w.finished() || w.tick % 5)
    return;
  // Keep a pre-existing body and bag even if a homeless group meets a
  // larger camp. A member can change groups only after seeing it in person.
  for (int i = 0; i < bandCount; ++i) {
    auto &band = bands.groups[i];
    std::erase_if(band.people, [&](const auto &m) { return !w.valid(m.person.id); });
    if (band.camp && !w.valid(band.camp)) {
      band.camp = band.returnBy = band.nextRaid = 0;
      band.nextSearch = w.tick + day / 4;
      band.loot = {};
      for (auto &m : band.people)
        m.retreatUntil = w.tick + tickRate * 8;
    }
    if (camps[i] || band.camp || band.people.empty())
      continue;
    for (auto it = band.people.begin(); it != band.people.end();) {
      auto &u = w.objects[it->person.id];
      bool recruited = false;
      for (int j = 0; j < bandCount && !recruited; ++j) {
        auto &host = bands.groups[j];
        if (j == i || !w.valid(host.camp) || host.people.empty() || distance(u.p, host.site) > 10.f ||
            !w.objects[host.camp].complete() || !w.visible(u.owner, w.objects[host.camp]))
          continue;
        --w.sides[u.owner].population;
        u.owner = players + j;
        ++w.sides[u.owner].population;
        it->arrived = true;
        it->restUntil = w.tick + tickRate * 6;
        host.people.push_back(std::move(*it));
        it = band.people.erase(it);
        w.issue(u, {Task::Move, 0, host.site});
        recruited = true;
      }
      if (!recruited)
        ++it;
    }
  }
  for (auto &band : bands.groups) {
    if (band.people.empty())
      continue;
    const bool established = band.camp && w.objects[band.camp].complete();
    const int origin=int(&band-bands.groups.data());
    if(camps[origin]&&w.valid(camps[origin]->hero.resident)&&camps[origin]->hero.order!=HeroOrder::Hunt){
      int index=0;
      for(auto& member:band.people)
        if(member.person.id!=camps[origin]->hero.resident)
          directBand(origin,band,member,index++);
      continue;
    }
    if (established)
      planRaid(w, band);
    for (auto &member : band.people) {
      if (camps[origin] && member.person.id==camps[origin]->hero.resident) continue;
      auto &u = w.objects[member.person.id];
      auto move = [&](Point destination, bool urgent = false) {
        if (u.order.task != Task::Move || u.order.p != destination)
          w.issue(u, {Task::Move, 0, destination});
        u.urgent = urgent;
      };
      if (!member.arrived) {
        if (distance(u.p, band.road) >= 3.f && w.tick - member.joined < day) {
          move(band.road);
          // An expulsion gives a short safe exit, not diplomatic immunity.
          if (w.tick - member.joined < day / 2)
            u.order.passage = int8_t(member.origin);
          else
            u.order.passage = -1;
          continue;
        }
        member.arrived = true;
        w.issue(u, {});
      }
      if (!band.camp) {
        if (w.tick < band.nextSearch) {
          if (distance(u.p, band.road) > 10.f)
            move(band.road, member.retreatUntil > w.tick);
          continue;
        }
        if (u.order.task == Task::Gather && w.valid(u.order.target))
          continue;
        auto &wood = member.person.possessions[Resource::Wood];
        const int cost = spec(Camp).cost[1];
        if (u.load) {
          // A former camp can be destroyed while a raid is returning.
          // Stow the original cargo before picking up any fresh timber.
          if (u.cargo == Resource::Gold)
            member.person.pocket += u.load;
          else
            member.person.possessions[u.cargo] += u.load;
          u.load = 0;
        }
        if (wood >= cost) {
          if (auto p = clearing(w, u, band.road)) {
            band.camp = w.spawn(Camp, u.owner, *p, false);
            if (!band.camp)
              continue;
            band.site = *p;
            wood -= cost;
            auto &camp = w.objects[band.camp];
            camp.angle = camp.lastAngle = steady::atan2(band.road.x - p->x, band.road.z - p->z);
            w.issue(u, {Task::Build, camp.id, camp.p});
            continue;
          }
        } else {
          int source = 0;
          float nearest = 12.f;
          w.space.terrainAround(u.p, nearest, [&](int id) {
            const auto &tree = w.objects[id];
            if (tree.kind != Tree || !tree.alive() || !tree.amount || w.sight[u.owner].at(tree.p) != 2)
              return;
            float d = distance(u.p, tree.p);
            if (d < nearest) {
              source = id;
              nearest = d;
            }
          });
          if (source) {
            w.issue(u, {Task::Gather, source, w.objects[source].p});
            continue;
          }
        }
        if (distance(u.p, band.site) < 2.f || u.stuck > 25 || u.order.task == Task::Idle) {
          const float a = (++band.searched + u.owner * 3) * 2.399963f;
          band.site = clampToMap(band.road + Point{steady::sin(a), steady::cos(a)} *
                                          (9.f + (band.searched % 4) * 5.f), 6.f);
        }
        move(band.site);
        continue;
      }
      auto &camp = w.objects[band.camp];
      if (!established) {
        if (u.order.task != Task::Build || u.order.target != camp.id)
          w.issue(u, {Task::Build, camp.id, camp.p});
        continue;
      }
      const bool home = distance(u.p, band.site) < camp.radius() + 1.55f;
      if (u.load && home) {
        band.loot[u.cargo] += u.load;
        u.load = 0;
        member.restUntil = w.tick + tickRate * 12;
      }
      if (u.hp * 2 < u.maxHp && w.tick - u.hurt < tickRate * 10)
        member.retreatUntil = w.tick + 10 * tickRate;
      if (u.load || member.retreatUntil > w.tick || member.restUntil > w.tick) {
        if (!home)
          move(band.site, member.retreatUntil > w.tick);
        else {
          if (u.order.task != Task::Guard)
            w.issue(u, {Task::Guard, 0, u.p});
          if (u.hp < u.maxHp && band.loot[Resource::Food] && w.tick % (tickRate * 4) == 0) {
            --band.loot[Resource::Food];
            u.hp = std::min(u.maxHp, u.hp + 6);
          }
        }
        continue;
      }
      // A cart looks tempting even when empty. Its actual contract and
      // goods become relevant only on a physical kill or hand-off.
      int target = 0;
      float best = 1.e6f;
      w.space.around(u.p, 12.f, [&](int id) {
        const auto &v = w.objects[id];
        if (!v.active() || !w.enemy(u.owner, v.owner) || !w.visible(u.owner, v) ||
            w.safeConduct(u.owner, v))
          return;
        float d = distance(u.p, v.p);
        if (d > 12.f || (!mobile(v.kind) && (!band.returnBy || (!store(v.kind) && v.kind != Market &&
                        !fortification(v.kind) && v.kind != Camp))))
          return;
        float score = d - (v.kind == Trader ? 12.f : v.kind == Worker ? 6.f : 0.f);
        if (v.armedThreat() && d < 2.7f)
          score -= 18.f;
        if (score < best) {
          target = id;
          best = score;
        }
      });
      if (target) {
        auto &v = w.objects[target];
        if (u.order.task != Task::Attack || u.order.target != target) {
          if (u.swing >= 0)
            continue;
          w.issue(u, {Task::Attack, target, v.p});
          member.taking = 0;
        }
        // Steal only unsecured goods, at arm's length after a short
        // uninterrupted hold. Public listings and family stores stay locked.
        if (v.owner >= 0 && v.owner < players && (store(v.kind) || v.kind == Market) && v.complete() &&
            atStore(u, v) && !w.wallCover(u.p, v.p)) {
          if (!member.taking)
            member.taking = w.tick;
          if (w.tick - member.taking >= tickRate * 2) {
            auto &victim = towns[v.owner];
            for (auto good : {Resource::Food, Resource::Wood, Resource::Gold}) {
              int &amount = victim.balance(w.sides[v.owner], good);
              if (amount <= 0)
                continue;
              u.load = std::min(amount, 4);
              u.cargo = good;
              amount -= u.load;
              victim.record(w.tick, Entry::Plundered, good, u.load);
              break;
            }
            member.taking = 0;
            member.retreatUntil = w.tick + 8 * tickRate;
            move(band.site, true);
          }
        } else
          member.taking = 0;
        continue;
      }
      member.taking = 0;
      if (band.returnBy) {
        move(band.objective);
        continue;
      }
      if (distance(u.p, band.road) > 4.f)
        move(band.road);
      else if (u.order.task != Task::Guard)
        w.issue(u, {Task::Guard, 0, u.p});
    }
  }
}
} // namespace battle::rts
