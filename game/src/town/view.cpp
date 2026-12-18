#include "view.hpp"
#include <bitset>
#include <cmath>

namespace battle::rts {
using namespace wire;
namespace {
int bounded(Reader &r, int maximum) {
  auto x = r.integer();
  if (x > uint32_t(maximum))
    throw Error{};
  return int(x);
}
int id(Reader &r) {
  int i = r.small();
  if (i >= maxObjects)
    throw Error{};
  return i;
}
int angle(float value) { return int(std::lround(std::remainder(value, 2 * pi) * 32767 / pi)) + 32768; }
} // namespace
Writer snapshot(const World &w, const TownView &t, int player) {
  Writer s(Message::View);
  const auto &side = w.sides[player];
  s.integer(w.tick);
  s.byte(w.winner + 1);
  s.small(side.base);
  s.point(side.capital);
  for (int value : side.stock)
    s.integer(value);
  for (int value : {side.ore, side.population, side.trips, t.armour, t.foodPrice, t.births, t.adultsGrown,
                    t.raidTick + 1})
    s.integer(value);
  for (int value : t.bonus)
    s.byte(value);
  s.small(int(t.families.size()));
  for (auto &f : t.families) {
    s.small(f.house);
    s.integer(f.coins);
    s.small(f.pantry);
    s.byte(f.memory);
    s.byte(f.hunger);
    s.small(f.births);
    s.byte(int(f.children.size()));
    for (int child : f.children)
      s.integer(child);
  }
  s.small(int(t.adults.size()));
  for (auto &a : t.adults) {
    s.small(a.id);
    s.small(a.family);
    s.byte(int(a.job));
    s.byte(int(a.choice));
    s.small(a.workplace);
    s.integer(a.since);
    s.integer(a.manualUntil);
  }
  auto &sight = w.sight[player];
  for (size_t i = 0; i < sight.tiles.size(); i += 4)
    s.byte(sight.tiles[i] | (sight.tiles[i + 1] << 2) | (sight.tiles[i + 2] << 4) |
           (sight.tiles[i + 3] << 6));
  auto emit = [&](int key, bool remains = false) {
    const Object &o = w.objects[key];
    bool own = o.owner == player;
    if ((remains ? !mobile(o.kind) : !o.alive()) || (!own && (o.inside || sight.at(o.p) != 2)))
      return;
    s.small(key);
    s.byte(int(o.kind));
    s.byte(o.owner + 1);
    s.point(o.p);
    s.small(angle(o.angle));
    s.small(o.hp);
    s.small(o.maxHp);
    s.integer(o.built);
    s.small(o.amount);
    if (!mobile(o.kind))
      return;
    if (remains) {
      s.integer(o.killed);
      s.byte(o.lost);
      s.point(o.impact);
    }
    s.small(own ? o.inside : 0);
    s.byte(int(o.order.task));
    int target = o.order.target;
    if (!w.valid(target) || (w.objects[target].owner != player &&
                             (w.objects[target].inside || sight.at(w.objects[target].p) != 2)))
      target = 0;
    s.small(target);
    s.byte(int(o.cargo));
    s.small(o.load);
    s.integer(o.swing + 1);
    s.byte(int(o.strike));
    s.byte(o.checked);
    s.integer(o.stagger + 100);
    s.integer(o.parrying + 100);
  };
  for (int key : w.actors)
    emit(key);
  for (int key : w.structures)
    emit(key);
  for (int key : w.sources)
    emit(key);
  for (int key : w.remains)
    emit(key, true);
  s.small(0);
  // A client needs the flight path and release time, never the planned damage.
  // Hide paths that would expose a shooter or destination behind the fog.
  for (auto &m : w.missiles) {
    if (sight.at(m.a) != 2 || sight.at(m.b) != 2)
      continue;
    s.small(m.from);
    s.byte(m.owner);
    s.byte(m.tower);
    s.integer(m.start);
    s.integer(m.arrive);
    s.point(m.a);
    s.point(clampToMap(m.b));
  }
  s.small(0);
  for (auto &fx : w.effects) {
    if ((fx.type != Effect::Fatal && fx.type != Effect::Wound && fx.type != Effect::Parry) ||
        sight.at(fx.p) != 2)
      continue;
    s.byte(1 + int(fx.type));
    s.point(fx.p);
    s.point(fx.dir);
    s.integer(fx.tick);
    s.byte(fx.player);
    s.byte(fx.value);
    s.integer(fx.seed);
  }
  s.byte(0);
  return s;
}
void receiveView(Reader &r, World &w, TownView &t, int player) {
  if (r.type != Message::View)
    throw Error{};
  auto &side = w.sides[player];
  int tick = bounded(r, 1000000000);
  if (tick < w.tick)
    throw Error{};
  w.tick = tick;
  w.winner = int(r.byte()) - 1;
  if (w.winner > players)
    throw Error{};
  side.base = id(r);
  side.capital = r.point();
  for (auto &value : side.stock)
    value = bounded(r, 1000000000);
  for (int *value : {&side.ore, &side.population, &side.trips, &t.armour, &t.foodPrice, &t.births,
                     &t.adultsGrown, &t.raidTick})
    *value = bounded(r, 1000000001);
  --t.raidTick;
  for (auto &value : t.bonus) {
    value = r.byte();
    if (value > 5)
      throw Error{};
  }
  int families = r.small();
  if (families > 200)
    throw Error{};
  t.families.resize(families);
  for (auto &f : t.families) {
    f.house = id(r);
    f.coins = bounded(r, 1000000000);
    f.pantry = r.small();
    f.memory = r.byte();
    f.hunger = r.byte();
    f.births = r.small();
    auto count = r.byte();
    if (count > 4)
      throw Error{};
    f.children.resize(count);
    for (auto &child : f.children)
      child = bounded(r, tick);
  }
  int adults = r.small();
  if (adults > 200)
    throw Error{};
  t.adults.resize(adults);
  for (auto &a : t.adults) {
    a.id = id(r);
    a.family = r.small();
    a.job = Job(r.byte());
    a.choice = Job(r.byte());
    a.workplace = id(r);
    if (!a.id || a.family >= families || a.job >= Job::Count || a.choice >= Job::Count)
      throw Error{};
    a.since = bounded(r, tick);
    a.manualUntil = bounded(r, tick + Community::day);
  }
  auto &tiles = w.sight[player].tiles;
  for (size_t i = 0; i < tiles.size(); i += 4) {
    int bits = r.byte();
    for (int j = 0; j < 4; j++) {
      tiles[i + j] = (bits >> (2 * j)) & 3;
      if (tiles[i + j] == 3)
        throw Error{};
    }
  }
  for (auto *list : {&w.actors, &w.structures, &w.sources}) {
    for (int key : *list)
      w.objects[key].hp = 0;
    list->clear();
  }
  w.remains.clear();
  std::bitset<maxObjects> seen;
  for (int key; (key = id(r)) != 0;) {
    if (key >= int(w.objects.size()))
      w.objects.resize(key + 1);
    auto &o = w.objects[key];
    if (seen[key])
      throw Error{};
    seen.set(key);
    bool tracked = o.id == key && o.mark == tick - 1;
    o.id = key;
    o.kind = Kind(r.byte());
    o.owner = int(r.byte()) - 1;
    if (o.kind >= Kind::Count || o.owner >= players || (mobile(o.kind) && o.owner < 0))
      throw Error{};
    Point pos = r.point();
    float facing = (r.small() - 32768) * pi / 32767.f;
    o.prev = tracked ? o.p : pos;
    o.lastAngle = tracked ? o.angle : facing;
    o.p = pos;
    o.velocity = (pos - o.prev) * float(tickRate);
    o.angle = facing;
    o.mark = tick;
    o.hp = r.small();
    o.maxHp = r.small();
    o.built = bounded(r, 10000000);
    o.amount = r.small();
    if (!o.maxHp || o.hp > o.maxHp || (!o.hp && !mobile(o.kind)))
      throw Error{};
    if (mobile(o.kind)) {
      if (!o.hp) {
        o.killed = bounded(r, tick);
        o.lost = r.byte();
        o.impact = r.point();
        if (o.lost != 0 && o.lost != 4 && o.lost != 7 && o.lost != 10 && o.lost != 12)
          throw Error{};
      }
      o.inside = id(r);
      o.order.task = Task(r.byte());
      o.order.target = id(r);
      o.cargo = Resource(r.byte());
      o.load = r.small();
      o.swing = bounded(r, tick + 1) - 1;
      o.strike = Strike(r.byte());
      o.checked = r.byte() != 0;
      o.stagger = bounded(r, tick + 100) - 100;
      o.parrying = bounded(r, tick + 200) - 100;
      if (o.order.task > Task::Garrison || o.cargo >= Resource::Count || o.strike > Strike::overhead)
        throw Error{};
      if (o.hp)
        w.actors.push_back(key);
      else
        w.remains.push_back(key);
    } else if (building(o.kind))
      w.structures.push_back(key);
    else
      w.sources.push_back(key);
  }
  w.missiles.clear();
  for (int from; (from = id(r)) != 0;) {
    Missile m{};
    m.from = from;
    m.owner = r.byte();
    m.tower = r.byte() != 0;
    m.start = bounded(r, tick);
    m.arrive = bounded(r, tick + tickRate * 10);
    m.a = r.point();
    m.b = r.point();
    if (m.owner >= players || m.arrive <= tick)
      throw Error{};
    w.missiles.push_back(m);
  }
  w.effects.clear();
  for (int type; (type = r.byte()) != 0;) {
    if (type > 1 + int(Effect::Parry))
      throw Error{};
    Effect fx{};
    fx.type = Effect::Type(type - 1);
    fx.p = r.point();
    fx.dir = r.point();
    fx.tick = bounded(r, tick);
    fx.player = r.byte();
    fx.value = r.byte();
    fx.seed = r.integer();
    if (fx.player >= players)
      throw Error{};
    w.effects.push_back(fx);
  }
  r.finish();
}
} // namespace battle::rts
