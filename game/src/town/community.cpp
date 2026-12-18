#include "community.hpp"
#include <algorithm>
#include <ranges>
namespace battle::rts {
using enum Kind;
namespace {
bool allowed(Kind k) {
  return k == House || k == Farm || k == Market || k == Forge || k == Depot || k == Barracks || k == Range ||
         k == Tower || k == Wall;
}
void changeRole(Object &u, Kind role) {
  int hp = spec(role).hp;
  u.hp = std::max(1, hp * u.hp / u.maxHp);
  u.kind = role;
  u.maxHp = hp;
  u.built = spec(role).seconds * tickRate * 100;
}
} // namespace
void Community::found(World &w) {
  w.managed = true;
  w.generate();
}
Community::Community(World &world) : w(world) {
  for (int id : w.actors) {
    auto &t = towns[w.objects[id].owner];
    int family = int(t.adults.size()) / 2;
    if (int(t.families.size()) <= family)
      t.families.emplace_back();
    t.adults.push_back({id, family});
  }
}
void Community::leave(Object &u) {
  if (!u.inside)
    return;
  auto &b = w.objects[u.inside];
  std::erase(b.sheltered, u.id);
  u.inside = 0;
  u.prev = u.p = w.nearby(b.p, b.radius() + .94f, u.id);
  w.issue(u, {});
}
int Community::project(int player, Kind k, Point point) {
  auto &side = w.sides[player];
  if (!allowed(k) || !w.canPlace(player, k, point) || !side.canPay(spec(k).cost))
    return 0;
  if (k == Depot) {
    int seam = w.nearest(-1, point, Ore);
    if (!seam || !w.sight[player].at(w.objects[seam].p) || distance(w.objects[seam].p, point) > 9)
      return 0;
  }
  int id = w.spawn(k, player, point, false);
  if (id)
    side.pay(spec(k).cost);
  return id;
}
std::string Community::request(int player, const Command &c) {
  if (player < 0 || player >= players || w.sides[player].defeated >= 0 || w.finished() || c.value < 0 ||
      c.target < 0 || c.ids.size() > maxSelection)
    return "Invalid town request.";
  auto &t = towns[player];
  if (c.verb == Verb::Project) {
    if (c.value >= kinds || !project(player, Kind(c.value), c.p))
      return "Check project cost, visibility and site.";
    return {};
  }
  if (c.verb == Verb::Pledge) {
    if (c.value <= 0 || c.value >= int(Job::Count) || c.target > 5)
      return "Choose a job and a bonus from 0 to 5.";
    t.bonus[c.value] = c.target;
    return {};
  }
  if (c.verb == Verb::Surrender || c.verb == Verb::Formation)
    return w.apply(player, c);
  if (c.verb == Verb::Buy || c.verb == Verb::Sell)
    return w.apply(player, c);
  bool assign = c.verb == Verb::Assign || c.verb == Verb::Release;
  if (!assign && c.verb != Verb::Go && c.verb != Verb::Target && c.verb != Verb::AttackMove &&
      c.verb != Verb::Hold && c.verb != Verb::Stop && c.verb != Verb::Patrol)
    return "Buildings cannot produce people. Set a project or assign a resident.";
  if (c.ids.empty() || (assign && c.value >= int(Job::Count)))
    return "Select residents and a valid job.";
  if (c.verb == Verb::Target && (!w.valid(c.target) || !w.visible(player, w.objects[c.target])))
    return "Target out of sight.";
  if (!std::isfinite(c.p.x) || !std::isfinite(c.p.z) || std::abs(c.p.x) > edge || std::abs(c.p.z) > edge)
    return "Outside the map.";
  std::vector<Resident *> group;
  for (int id : c.ids) {
    auto found = std::ranges::find(t.adults, id, &Resident::id);
    if (found == t.adults.end() || !w.valid(id) || w.objects[id].owner != player)
      return "Choose your own residents.";
    group.push_back(&*found);
  }
  for (auto *person : group) {
    auto &u = w.objects[person->id];
    leave(u);
    person->workplace = 0;
    person->since = w.tick;
    person->choice = c.verb == Verb::Assign ? Job(c.value) : Job::Auto;
    person->manualUntil = assign ? 0 : w.tick + day / 4;
    if (assign) {
      if ((u.kind == Guard && person->choice != Job::Watch) ||
          (u.kind == Trader && person->choice != Job::Trade) ||
          (u.kind == Bowman && person->choice != Job::Archer)) {
        if (military(u.kind))
          ++t.armour;
        u.load = 0;
        changeRole(u, Worker);
      }
      w.issue(u, {});
    }
  }
  return assign ? std::string{} : w.apply(player, c);
}
// Grown residents can leave together once two households have an extra adult.
// Their starting food and money come out of their families' existing supplies.
void Community::growFamilies(TownView &t) {
  std::vector<int> count(t.families.size());
  for (auto &a : t.adults)
    ++count[a.family];
  Resident *first = nullptr;
  for (auto &a : std::views::reverse(t.adults)) {
    if (count[a.family] <= 2 || !t.families[a.family].house)
      continue;
    if (!first) {
      first = &a;
      continue;
    }
    if (first->family == a.family)
      continue;
    Family next;
    next.coins = next.pantry = 0;
    int index = int(t.families.size());
    for (auto *member : {first, &a}) {
      auto &source = t.families[member->family];
      int n = count[member->family]--;
      int coins = source.coins / n, food = source.pantry / n;
      source.coins -= coins;
      next.coins += coins;
      source.pantry -= food;
      next.pantry += food;
      next.memory = std::max(next.memory, source.memory);
      member->family = index;
    }
    t.families.push_back(next);
    first = nullptr;
  }
}
void Community::needs(int player, TownView &t) {
  auto &side = w.sides[player];
  std::erase_if(t.adults, [&](auto &a) { return !w.valid(a.id); });
  // Remove empty households without invalidating the remaining family indices.
  std::vector<int> index(t.families.size(), -1);
  for (auto &a : t.adults)
    index[a.family] = 0;
  int live = 0;
  for (int i = 0; i < int(t.families.size()); ++i) {
    auto &f = t.families[i];
    if (index[i] < 0 && f.children.empty()) {
      side.stock[3] += f.coins;
      side.stock[0] += f.pantry;
      continue;
    }
    index[i] = live;
    if (i != live)
      t.families[live] = std::move(f);
    ++live;
  }
  t.families.resize(live);
  for (auto &a : t.adults)
    a.family = index[a.family];
  growFamilies(t);
  int headcount = int(t.adults.size());
  for (auto &family : t.families)
    headcount += int(family.children.size());
  const bool market = w.count(player, Market) > 0;
  t.foodPrice = side.stock[0] < headcount * 2 ? 3 : side.stock[0] < headcount * 4 ? 2 : 1;
  bool raid = side.warning >= 0 && side.warning > t.raidTick;
  if (raid)
    t.raidTick = side.warning;
  for (int i = 0; i < int(t.families.size()); i++) {
    auto &f = t.families[i];
    if (!w.valid(f.house)) {
      f.house = 0;
      for (int id : w.structures) {
        auto &b = w.objects[id];
        if (b.owner == player && b.alive() && b.kind == House && b.complete() &&
            std::ranges::find(t.families, id, &Family::house) == t.families.end()) {
          f.house = id;
          break;
        }
      }
    }
    if (raid)
      f.memory = std::min(100, f.memory + 62);
    else if (w.tick % (tickRate * 6) == 0 && f.memory)
      --f.memory;
    int adults = int(std::ranges::count(t.adults, i, &Resident::family));
    int mouths = adults + int(f.children.size());
    if (!mouths) {
      f.house = 0;
      continue;
    }
    if (w.tick % (day / 4) == 0) {
      // Before a market is built the founding hall dispenses rations.
      int wanted = std::max(0, 2 * mouths - f.pantry);
      int bought = std::min({wanted, side.stock[0], market ? f.coins / t.foodPrice : wanted});
      f.pantry += bought;
      side.stock[0] -= bought;
      if (market) {
        f.coins -= bought * t.foodPrice;
        side.stock[3] += bought * t.foodPrice;
      }
      f.hunger = std::clamp(f.hunger + (f.pantry < mouths ? 1 : -1), 0, 8);
      f.pantry = std::max(0, f.pantry - mouths);
    }
    if (!f.house)
      continue;
    if (!f.children.empty() && w.tick - f.children.front() >= 3 * day) {
      auto &home = w.objects[f.house];
      int id = w.spawn(Worker, player, w.nearby(home.p, home.radius() + 1, w.tick + i));
      if (id) {
        t.adults.push_back({id, i});
        ++t.adultsGrown;
        f.children.erase(f.children.begin());
      }
    }
    if (w.tick % day == 0 && adults >= 2 && mouths < 4 && !f.hunger && f.pantry >= 2 && f.coins >= 4 &&
        headcount < w.config.limit) {
      f.children.push_back(w.tick);
      ++f.births;
      ++t.births;
      ++headcount;
      f.pantry -= 2;
      w.notify(player, "A child was born.", w.objects[f.house].p);
    }
  }
}
void Community::schedule(int player, TownView &t) {
  auto &side = w.sides[player];
  int second = w.tick / tickRate;
  int market = w.nearest(player, side.capital, Market), forge = w.nearest(player, side.capital, Forge);
  int barracks = w.nearest(player, side.capital, Barracks);
  int range = w.nearest(player, side.capital, Range);
  int mine = w.nearest(player, side.capital, Depot);
  auto demandFor = [&](Job j) {
    return t.bonus[int(j)] || std::ranges::any_of(t.adults, [&](auto &r) { return r.choice == j; });
  };
  bool bows = demandFor(Job::Archer), watch = demandFor(Job::Watch);
  int food = w.deposit(player, Farm, side.capital);
  if (!food)
    food = w.deposit(player, Berries, side.capital);
  int timber = w.deposit(player, Tree, side.capital);
  int stone = w.deposit(player, Rock, side.capital);
  int seam = mine ? w.deposit(player, Ore, w.objects[mine].p) : 0;
  if (seam && distance(w.objects[seam].p, w.objects[mine].p) > 9)
    seam = 0;
  int camp = side.base, projectId = 0, best = 0;
  bool afraid = std::ranges::any_of(t.families, [](auto &f) { return f.memory > 25; });
  for (int id : w.structures) {
    auto &b = w.objects[id];
    if (b.owner != player || !b.alive() || b.complete())
      continue;
    int rank = b.kind == Town                                      ? 100
               : b.kind == House                                   ? 40
               : afraid && (b.kind == Tower || b.kind == Barracks) ? 60
               : b.kind == Depot                                   ? 24 + t.bonus[int(Job::Ore)] * 5
                                                                   : 25;
    if (rank > best) {
      projectId = id;
      best = rank;
    }
  }
  // Two cottages are included in the founding supplies. Once the hall
  // is finished families bid for further homes from the common wood pile.
  if (!projectId && second % 4 == 0) {
    bool homeless = std::ranges::any_of(t.families, [](auto &f) { return !f.house; });
    Kind demand = homeless                 ? House
                  : !market                ? Market
                  : !w.count(player, Farm) ? Farm
                  : !mine && (afraid || watch || bows || demandFor(Job::Ore) || demandFor(Job::Smith) ||
                              w.config.slots[player].bot())
                      ? Depot
                  : mine && !forge          ? Forge
                  : forge && bows && !range ? Range
                  : forge && !barracks      ? Barracks
                                            : Count;
    if (demand != Count) {
      Point centre = side.capital;
      if (demand == Depot) {
        int ore = w.deposit(player, Ore, centre);
        if (ore)
          centre = w.objects[ore].p;
      }
      for (int n = 0; n < 128 && !projectId; n++) {
        float a = n * 2.399963f;
        float radius = demand == Depot ? 5.1f + .027f * n : 8.2f + .082f * n;
        projectId = project(player, demand, centre + Point{std::sin(a), std::cos(a)} * radius);
      }
    }
  }
  int guards = w.count(player, Guard), archers = w.count(player, Bowman);
  int recruits = std::min(int(t.adults.size()) / 3, (afraid ? 2 : 0) + t.bonus[int(Job::Watch)] +
                                                        (w.config.slots[player].bot() ? 2 : 0));
  std::array<int, int(Job::Count)> assigned{};
  for (auto &r : t.adults)
    ++assigned[int(r.job)];
  for (auto &r : t.adults) {
    Object &u = w.objects[r.id];
    auto &family = t.families[r.family];
    if (r.manualUntil > w.tick)
      continue;
    auto wage = [&]() {
      int pay = std::min(side.stock[3], 1 + t.bonus[int(r.job)]);
      side.stock[3] -= pay;
      family.coins += pay;
    };
    if (u.kind == Guard || u.kind == Bowman) {
      if (!u.enemy && u.order.task == Task::Idle && w.config.slots[player].bot() && second >= 165) {
        for (auto &rival : w.sides)
          if (rival.base && w.enemy(player, w.objects[rival.base].owner)) {
            w.issue(u, {Task::AttackMove, 0, rival.capital});
            break;
          }
      }
      continue;
    }
    int hourNow = hour(w.tick + int(hash(r.id) % 7) * tickRate);
    bool night = hourNow >= 21 || hourNow < 6;
    if (night && family.house && u.kind == Worker && r.choice == Job::Auto) {
      if (u.inside != family.house) {
        leave(u);
        if (u.order.task != Task::Garrison || u.order.target != family.house)
          w.issue(u, {Task::Garrison, family.house, w.objects[family.house].p});
      }
      r.workplace = 0;
      continue;
    }
    if (u.inside && u.inside != r.workplace)
      leave(u);
    if (u.kind == Trader) {
      int post = w.nearest(-1, u.p, Post);
      if (market && post) {
        if (u.order.task != Task::Trade)
          w.issue(u, {Task::Trade, post, w.objects[post].p});
        if (second % 15 == 0)
          wage();
        continue;
      }
      changeRole(u, Worker);
      u.load = 0;
      w.issue(u, {});
    }
    if (u.inside && u.inside == r.workplace) {
      if (!r.since)
        r.since = w.tick;
      if (w.tick - r.since < tickRate * 6)
        continue;
      if (r.job == Job::Smith && side.ore >= 4 && side.stock[1] >= 2) {
        side.ore -= 4;
        side.stock[1] -= 2;
        ++t.armour;
        wage();
      } else if (r.job == Job::Archer && t.armour && side.stock[1] >= 6) {
        --t.armour;
        side.stock[1] -= 6;
        ++archers;
        changeRole(u, Bowman);
        wage();
      } else if (r.job == Job::Watch && t.armour) {
        --t.armour;
        ++guards;
        changeRole(u, Guard);
        wage();
      }
      leave(u);
      r.workplace = 0;
      if (u.kind == Guard || u.kind == Bowman)
        continue;
    }
    if (u.order.task == Task::Garrison && r.workplace && w.valid(r.workplace))
      continue;
    if (u.paidWork >= tickRate * 5) {
      u.paidWork -= tickRate * 5;
      wage();
    }
    if (u.order.task == Task::Deposit || u.order.task == Task::Build || u.enemy)
      continue;
    if (u.load && w.valid(camp) && w.objects[camp].complete() &&
        (u.order.task != Task::Gather || w.tick - r.since >= tickRate * 15)) {
      w.issue(u, {Task::Deposit, camp});
      continue;
    }
    if (u.order.task == Task::Gather && w.tick - r.since < tickRate * 15)
      continue;
    --assigned[int(r.job)];
    Job job = Job::Auto;
    int target = 0, score = -10000;
    auto bid = [&](Job j, int site, int value, int limit) {
      if (!site || !w.valid(site) || (r.choice != Job::Auto && r.choice != j))
        return;
      int count = assigned[int(j)];
      if (count >= limit && r.choice == Job::Auto)
        return;
      int weight = value + int(hash(r.id * 41 + int(j)) % 10) + 6 * t.bonus[int(j)] - count * 7;
      if (weight > score) {
        score = weight;
        target = site;
        job = j;
      }
    };
    bid(Job::Build, projectId, projectId == camp ? 140 : 68, projectId == camp ? 8 : 3);
    if (w.valid(camp) && w.objects[camp].complete()) {
      bid(Job::Food, food, side.stock[0] < 70 || family.hunger ? 76 : 33, 3);
      bid(Job::Timber, timber, side.stock[1] < 200 ? 64 : 36, 3);
      bid(Job::Stone, stone, side.stock[2] < 100 ? 48 : 27, 2);
      bid(Job::Ore, seam, side.ore < 15 ? 54 : 22, 2);
      if (side.ore >= 4 && side.stock[1] >= 2 && t.armour < 4)
        bid(Job::Smith, forge, 62, 1);
      if (t.armour && (guards < recruits || r.choice == Job::Watch))
        bid(Job::Watch, barracks, 77 + family.memory / 4, 1);
      if (t.armour && side.stock[1] >= 6 && (archers < t.bonus[int(Job::Archer)] || r.choice == Job::Archer))
        bid(Job::Archer, range, 76 + family.memory / 4, 1);
      bid(Job::Trade, market, 41, 1);
    }
    ++assigned[int(job)];
    if (job == r.job && u.order.task == Task::Gather && target == u.order.target) {
      r.since = w.tick;
      continue;
    }
    w.issue(u, {});
    r.job = job;
    r.workplace = target;
    r.since = w.tick;
    if (!target)
      continue;
    if (job == Job::Trade) {
      u.home = target;
      changeRole(u, Trader);
    } else if (job == Job::Smith || job == Job::Watch || job == Job::Archer) {
      r.since = 0;
      w.issue(u, {Task::Garrison, target, w.objects[target].p});
    } else
      w.issue(u, {job == Job::Build ? Task::Build : Task::Gather, target, w.objects[target].p});
  }
}
void Community::step() {
  if (w.finished())
    return;
  w.step();
  if (w.tick % tickRate || w.finished())
    return;
  for (int i = 0; i < players; i++)
    if (w.sides[i].defeated < 0) {
      needs(i, towns[i]);
      schedule(i, towns[i]);
    }
}
} // namespace battle::rts
