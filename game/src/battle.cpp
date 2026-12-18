#include "battle.hpp"
#include <stdexcept>

namespace battle {
namespace {
constexpr int width = 112;
constexpr float cell = 2.0f;
int square(Point p) { return int(p.x / cell + width / 2) + width * int(p.z / cell + width / 2); }
int lane(Point p) { return int(p.z / cell + 48); }
float bounded(float x) { return std::clamp(x, -88.f, 88.f); }

}  // namespace

// A stance foot stays at its world position. Only a swinging foot acquires a new
// landing point, including the distance the pelvis will travel before touchdown.
void stepFeet(Soldier& u,bool reset){
  const Point forward{std::sin(u.facing),std::cos(u.facing)}, across{forward.z,-forward.x};
  const float run = ease((std::sqrt(u.velocity.sq())-.55f)/2.5f);
  const float lunge=wave(u.phase,.05f,.40f,.83f);
  u.stepClock-=step;
  const int first=u.lead;
  for(int pass=0;pass<2;pass++){
    int k=(first+pass)%2;
    Foot& f=u.feet[k];
    float s=k?-1.f:1.f;
    Point stance=u.p+(across*(s*(.167f-.061f*run))+forward*((s*.177f+(!k?.217f*lunge:0))*(1-run)))*u.scale();
    float angle=wrap(u.facing+s*(k?.49f:.10f)*(1-run));
    if(reset || (f.at-u.p).sq()>1.69f){
      f={};
      f.at=f.previous=stance;
      f.turn=f.lastTurn=angle;
      continue;
    }
    f.previous=f.at;
    f.lastLift=f.lift;
    f.lastTurn=f.turn;
    float threshold=.135f+.072f*run;
    if(f.progress>=1 && u.stepClock<=0 &&
       ((f.at-stance).sq()>threshold*threshold || std::abs(wrap(angle-f.turn))>.48f)){
      f.start=f.at;
      f.duration=.19f-.02f*run+.022f*u.seed;
      f.end=stance+u.velocity*(f.duration+.069f);
      f.fromTurn=f.turn;
      f.toTurn=angle;
      f.progress=0;
      u.stepClock=f.duration-.033f*run;
      u.lead=1-k;
    }
    if(f.progress<1){
      f.progress=std::min(1.f,f.progress+step/f.duration);
      float a=ease(f.progress);
      // Re-plan a braking or turning step before its last third.
      if(f.progress<.65f){
        Point aim=stance+u.velocity*((1-f.progress)*f.duration+.069f);
        f.end=f.end+(aim-f.end)*.35f;
      }
      f.at=f.start+(f.end-f.start)*a;
      f.turn=wrap(f.fromTurn+wrap(f.toTurn-f.fromTurn)*a);
      f.lift=(.061f+.157f*run)*wave(f.progress,0,.41f,1);
    }
  }
}

Battle::Battle(int n, uint32_t seed) : each(n), grid(width * width), seed_(seed) {
  if (n < 1 || n > maxArmy) throw std::invalid_argument("Army size outside 1..12288");
  units.resize(n * 2);
  next.resize(units.size());
  actions.resize(units.size());
  alive = {n, n};
  const int columns = std::max(1, int(std::ceil(std::sqrt(n * (n > 8192 ? 2.f : 1.62f)))));
  const float depth = n > 8192 ? 1.f : n < 500 ? 1.38f : 1.04f, spacing = n > 8192 ? 1.04f : n < 500 ? 1.48f : 1.10f;
  extentX = 9.f + float((n - 1) / columns) * depth;
  extentZ = (columns - 1) * spacing * .5f + 1.9f;
  for (int i = 0; i < n * 2; i++) {
    Soldier& u = units[i];
    const int rank = (i % n) / columns, col = (i % n) % columns;
    const float face = i < n ? 1.f : -1.f;
    u.side = i / n;
    u.wing = std::min(2, (col * 3 + 1) / columns);
    u.seed = random(i + seed);
    u.p =
        u.previous = {-face * (4.65f + rank * depth + (u.wing == 1 ? 0.f : 1.6f) + .33f * u.seed +
                               std::min(1.f, n / 128.f) * (1.25f + 1.18f * std::sin(col * .32f + u.side * pi))),
                      (col - .5f * (columns - 1)) * spacing + (u.wing - 1) * 1.9f + .19f * random(i + seed + 19)};
    u.gait = u.seed * 2 * pi;
    u.facing = u.lastFacing = face * pi / 2;
    u.wait = .85f + .55f * random(i+seed+91);
    u.lead = u.seed>.5f;
    stepFeet(u,true);
  }
}
int Battle::selected() const {
  return int(std::ranges::count_if(units, [](const Soldier& s) { return s.selected && s.alive(); }));
}
void Battle::select(int wing) {
  for (auto& u : units) u.selected = u.side == 0 && u.alive() && (wing < 0 || u.wing == wing);
}

void Battle::command(Order order, Point goal) {
  std::vector<Soldier*> formation;
  for (auto& u : units)
    if (u.selected && u.alive()) {
      u.order = order;
      u.goal = u.p;
      if (order == Order::march || order == Order::assault) formation.push_back(&u);
    }
  if (formation.empty()) return;
  // Sort into lanes then ranks. Nearby soldiers keep their neighbours as they wheel around.
  std::ranges::stable_sort(formation, {}, [](const Soldier* u) { return u->p.z; });
  int lanes = int(std::ceil(std::sqrt(1.6f * formation.size())));
  int ranks = int((formation.size() + lanes - 1) / lanes);
  goal.x = std::clamp(goal.x, -88.f + .5f * ranks, 88.f - .5f * ranks);
  goal.z = std::clamp(goal.z, -88.f + .53f * lanes, 88.f - .53f * lanes);
  for (int i = 0; i < int(formation.size()); i += ranks) {
    const int count = std::min(ranks, int(formation.size()) - i);
    std::ranges::stable_sort(formation.begin() + i, formation.begin() + i + count, {},
                             [](const Soldier* u) { return u->p.x; });
    for (int j = 0; j < count; j++)
      formation[i + j]->goal = goal + Point{(j - .5f * (count - 1)), (i / ranks - .5f * (lanes - 1)) * 1.06f};
  }
}

void Battle::locate() {
  std::ranges::fill(grid, -1);
  for (auto& line : front) line.fill(-1);
  for (int i = 0; i < int(units.size()); i++) {
    auto& u = units[i];
    if (!u.alive()) continue;
    int& head = grid[square(u.p)];
    next[i] = head;
    head = i;
    int& leader = front[u.side][lane(u.p)];
    if (leader < 0 || (u.side == 0 ? u.p.x > units[leader].p.x : u.p.x < units[leader].p.x)) leader = i;
  }
  // Fill empty lanes from the nearest occupied one so isolated flanks can still close.
  for (auto& line : front) {
    int last = -1;
    for (int& id : line) {
      if (id >= 0)
        last = id;
      else
        id = last;
    }
    last = -1;
    for (int k = 95; k >= 0; k--) {
      int& id = line[k];
      if (id >= 0 && lane(units[id].p) == k) last = id;
      if (last >= 0 && (id < 0 || lane(units[last].p) - k < k - lane(units[id].p))) id = last;
    }
  }
}

void Battle::plan(int i) {
  const Soldier& u = units[i];
  Action& a = actions[i];
  a = {};
  a.phase = u.phase;
  const int at = square(u.p);
  // Cap the closing speed behind a slower rank. A push alone lets the weight
  // of thousands of soldiers crush the front into a single line.
  const int leader = front[1 - u.side][lane(u.p)];
  const bool charging = u.order == Order::charge && leader >= 0;
  Point ahead = ((charging ? units[leader].p : u.goal) - u.p).unit();
  float room = 5;
  Point separate{};
  float best = 4.f;
  for (int dz = -width; dz <= width; dz += width)
    for (int dx = -1; dx <= 1; dx++)
      for (int j = grid[at + dz + dx]; j >= 0; j = next[j]) {
        if (j == i) continue;
        const auto& v = units[j];
        const Point delta = u.p - v.p;
        const float d = delta.sq();
        const bool foe = u.side != v.side;
        if (!foe && d < 2.6f) {
          float along = -delta.x * ahead.x - delta.z * ahead.z;
          float across = delta.x * ahead.z - delta.z * ahead.x;
          if (along > 0 && std::abs(across) < .76f) {
            float follow = std::max(0.f, v.velocity.x * ahead.x + v.velocity.z * ahead.z);
            float space = std::sqrt(.97f * .97f - across * across);
            room = std::min(room, std::max(0.f, follow + (along - space) * 6.5f));
          }
        }
        const float gap = foe ? 1.35f : (each < 500 ? 1.076f : .917f);
        if (d < gap * gap) {
          float len = std::sqrt(std::max(.000001f, d));
          separate = separate + delta * ((gap / len - 1) * (foe ? 24.f : 19.f));
        }
        if (foe && d < best) {
          best = d;
          a.enemy = j;
        }
      }
  const bool marching = u.order == Order::march;
  Point move{};
  if (!marching && a.enemy >= 0) {
    const Point dir = (units[a.enemy].p - u.p).unit();
    const float approach = std::clamp((std::sqrt(best) - 1.38f - .072f*std::sin(.049f*ticks+u.seed*21) - .14f*(u.flinch>0)) * 5.f, -.7f, 2.8f);
    move = dir * approach + Point{-dir.z, dir.x} * (.54f * std::sin(.059f * ticks + 21 * u.seed));
    if (u.order == Order::hold && (u.p - u.goal).sq() > 1.2f) move = (u.goal - u.p).unit();
  } else if (u.order != Order::charge) {
    const Point delta = u.goal - u.p;
    move = delta.unit() * std::min(4.3f, delta.sq() * 4 + .07f);
  } else {
    if (leader >= 0) {
      Point delta = units[leader].p - u.p;
      // Avoid funnelling every rank into the exact same file.
      if (std::abs(delta.z) < cell && std::abs(delta.x) > 2) delta.z *= .09f;
      // Files in the outer wings peel out around the edges as the centre engages.
      if (u.wing != 1 && ticks < 650 && std::abs(delta.x) > 2.5f) {
        float outward = u.wing == 0 ? -1.f : 1.f;
        float flank = ease((std::abs(u.p.z) / extentZ - .65f) * 3);
        delta.z += outward * std::min(4.2f, delta.sq() * .075f) * flank * wave(float(ticks), 0, 156, 650);
      }
      move = delta.unit() * (3.65f + .85f * u.seed);
    }
  }
  if (u.phase < .93f && !marching) move = move * .28f;
  if (a.enemy < 0 || marching) {
    float excess = move.x * ahead.x + move.z * ahead.z - room;
    if (excess > 0) move = move - ahead * excess;
  }
  a.velocity = move + separate;
  if (a.velocity.sq() > 23) a.velocity = a.velocity.unit() * 4.795f;
}

void Battle::fight(int i) {
  Soldier& u = units[i];
  Action& a = actions[i];
  const uint32_t dice = hash(seed_ + uint32_t(ticks) * 15731u + uint32_t(i));
  u.wait = std::max(0.f, u.wait - step);
  u.parry = std::max(0.f, u.parry - step);
  u.flinch = std::max(0.f, u.flinch - step);
  u.block = std::max(0.f, u.block - step);
  if (u.phase >= 1 && a.enemy >= 0 && u.order != Order::march && u.wait <= 0 && u.flinch < .12f) {
    const Point d = units[a.enemy].p - u.p;
    const float angle = wrap(std::atan2(d.x, d.z) - u.facing);
    if (d.sq() < 1.56f * 1.56f && std::abs(angle) < .63f) {
      u.target = a.enemy;
      u.phase = 0;
      u.strike = Strike(dice % 4);
      u.checked = false;
    }
  }
  if (u.phase >= 1) return;
  const float before = u.phase;
  u.phase = std::min(1.f, before + step / u.duration());
  if (before < contact && u.phase >= contact) {
    const auto& v = units[u.target];
    const Point d = v.p - u.p;
    const float range = u.strike == Strike::thrust ? 1.78f : 1.63f;
    if (!v.alive() || d.sq() > range * range || std::abs(wrap(std::atan2(d.x, d.z) - u.facing)) > .87f) {
      misses++;
      return;
    }
    const bool faces = std::abs(wrap(std::atan2(-d.x, -d.z) - v.facing)) < 1.45f;
    const bool clash = faces && v.target == i && std::abs(actions[u.target].phase - contact) < .045f;
    const bool defended = faces && (clash || v.parry > .045f);
    if (defended) {
      actions[u.target].block = true;
      blocks++;
    } else {
      auto& recipient = actions[u.target];
      recipient.damage += (u.strike == Strike::overhead ? 35 : 23) + int(dice % 8);
      recipient.impulse = d.unit();
      if (u.strike != Strike::thrust) {
        recipient.cut = (dice & 128u) ? (u.strike == Strike::left ? 10 : 12) : ((dice & 256u) ? 4 : 7);
      }
      hits++;
    }
    u.checked = defended;
    impacts.push_back({u.p + d * (defended ? .57f : .83f), 0, defended, dice});
  }
  if (u.phase == 1) u.wait = .048f + .224f * random(dice) + (u.checked ? .096f : 0.f);
}

void Battle::tick() {
  ++ticks;
  for (auto& fx : impacts) fx.age += step;
  std::erase_if(impacts, [](auto& fx) { return fx.age > .31f; });
  const bool done = ended();
  if (!done) {
    locate();
    for (int i = 0; i < int(units.size()); i++)
      if (units[i].alive()) plan(i);
    // Decide guards from the same snapshot, before advancing a single attack clock.
    for (int i = 0; i < int(units.size()); i++) {
      auto& u = units[i];
      if (!u.alive() || u.phase < .8f || u.order == Order::march || u.parry > 0) continue;
      const int j = actions[i].enemy;
      if (j < 0) continue;
      const auto& v = units[j];
      if (v.target == i && v.phase >= .16f && v.phase < .24f &&
          random(i + seed_ + uint32_t(ticks / 15) * 371u) < .52f) {
        u.parry = .42f;
        u.wait = .36f;
      }
    }
    for (int i = 0; i < int(units.size()); i++)
      if (units[i].alive()) fight(i);
  }
  // Apply all damage together, including mutual kills.
  for (int i = 0; i < int(units.size()); i++) {
    auto& u = units[i];
    u.previous = u.p;
    u.lastFacing = u.facing;
    if (!u.alive()) {
      u.death = std::min(25.f, u.death + step);
      continue;
    }
    const Action a = done ? Action{} : actions[i];
    if (a.damage) {
      u.hp = std::max(0, u.hp - a.damage);
      u.flinch = .29f;
      const auto salt = hash(uint32_t(i) + uint32_t(ticks) * 7411u);
      if (!u.alive() && a.cut) {
        u.severed = a.cut;
        ++severances;
      }
      Point dir = a.impulse;
      if (u.severed) {
        const float side = (u.severed == 4 || u.severed == 10) ? 1.f : -1.f;
        dir = Point{side * std::cos(u.facing), -side * std::sin(u.facing)} + dir * .35f;
      }
      wounds.push_back({u.p, dir, ticks, salt, u.severed && u.severed < 9 ? .46f : 1.21f, !u.alive()});
      if (!u.alive()) {
        alive[u.side]--;
        u.selected = false;
        continue;
      }
    }
    if (a.block) u.block = .22f;
    if (done) {
      u.phase = std::min(1.f, u.phase + step / u.duration());
      u.parry = u.block = u.flinch = 0;
    }
    if ((u.order == Order::march || u.order == Order::assault) && (u.goal - u.p).sq() < .10f)
      u.order = u.order == Order::march ? Order::hold : Order::charge;
    u.velocity = u.velocity + (a.velocity - u.velocity) * .34f;
    u.p = u.p + u.velocity * step;
    u.p = {bounded(u.p.x), bounded(u.p.z)};
    Point look = u.velocity;
    int opponent = (u.phase < .76f && u.target >= 0) ? u.target : a.enemy;
    if (opponent >= 0 && u.order != Order::march) look = units[opponent].p - u.p;
    if (look.sq() > .11f)
      u.facing = wrap(u.facing + std::clamp(wrap(std::atan2(look.x, look.z) - u.facing), -.118f, .118f));
    const float speed = std::sqrt(u.velocity.sq());
    u.running += (std::min(1.f, speed * .35f) - u.running) * .23f;
    u.stride = std::min(speed * step * 2.65f, .26f);
    u.gait = std::fmod(u.gait + u.stride, 2 * pi);
    stepFeet(u,false);
  }
}

void Battle::advance(double dt) {
  remainder += dt;
  while (remainder >= 1. / 60) {
    tick();
    remainder -= 1. / 60;
  }
  alpha = float(remainder * 60);
}
}  // namespace battle
