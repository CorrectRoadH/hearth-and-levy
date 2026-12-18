#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace battle {

constexpr float pi = 3.14159265f, step = 1.f / 60, contact = .58f;
constexpr int maxArmy = 12288;
struct Point {
  float x = 0, z = 0;
  Point operator+(Point b) const { return {x + b.x, z + b.z}; }
  Point operator-(Point b) const { return {x - b.x, z - b.z}; }
  Point operator*(float f) const { return {x * f, z * f}; }
  float sq() const { return x * x + z * z; }
  Point unit() const { return *this * (1.f / std::sqrt(std::max(.000001f, sq()))); }
};

inline float wrap(float a) {
  if (a > pi) a -= 2 * pi;
  if (a < -pi) a += 2 * pi;
  return a;
}
inline float ease(float x) {
  x = std::clamp(x, 0.f, 1.f);
  return x * x * (3 - 2 * x);
}
inline float wave(float x, float from, float peak, float to) {
  return ease((x - from) / (peak - from)) - ease((x - peak) / (to - peak));
}
inline uint32_t hash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  return x ^ (x >> 16);
}
inline float random(uint32_t x) { return float(hash(x) >> 8) * (1.f / 16777216); }

enum class Order { charge, hold, march, assault };
enum class Strike { right, left, thrust, overhead };
constexpr std::array<float, 4> durations{.64f, .64f, .54f, .74f};

struct Foot {
  Point previous,at,start,end;
  float progress=1, duration=.2f, lift=0,lastLift=0,turn=0,lastTurn=0,fromTurn=0,toTurn=0;
};
struct Soldier {
  std::array<Foot,2> feet{};
  int lead=0;
  float stepClock=0;
  float scale() const {return .924f + .147f * seed;}
  Point p, previous, velocity, goal;
  float facing = 0, lastFacing = 0, gait = 0, running = 0, stride = 0, seed = 0;
  int side = 0, wing = 0, hp = 100, target = -1;
  bool selected = false, checked = false;
  int severed = 0;  // lower limb joint detached at a fatal cut
  Order order = Order::charge;
  Strike strike = Strike::right;
  float phase = 1, wait = 0, parry = 0, flinch = 0, death = 0, block = 0;
  bool alive() const { return hp > 0; }
  float duration() const { return durations[size_t(strike)] * (.93f + .14f * seed); }
};

void stepFeet(Soldier& u, bool reset);

struct Impact {
  Point p;
  float age;
  bool blocked;
  uint32_t seed;
};

struct Wound {
  Point p, direction;
  int tick;
  uint32_t seed;
  float height;
  bool fatal;
};

class Battle {
 public:
  explicit Battle(int each, uint32_t seed = 913);
  void tick();
  void select(int wing);  // -1 for the entire army
  void command(Order order, Point goal = {});
  void advance(double dt);
  int selected() const;
  int each;
  int ticks = 0, hits = 0, blocks = 0, misses = 0;
  float alpha = 0, extentX, extentZ;
  std::vector<Soldier> units;
  std::array<int, 2> alive{};
  std::vector<Impact> impacts;
  std::vector<Wound> wounds;
  int severances = 0;
  bool ended() const { return !alive[0] || !alive[1]; }
  float time() const { return (float(ticks) + alpha) * step; }

 private:
  struct Action {
    Point velocity;
    int enemy = -1, damage = 0;
    bool block = false;
    int cut = 0;
    Point impulse{};
    float phase = 1;
  };
  std::vector<Action> actions;
  std::vector<int> grid, next;
  std::array<std::array<int, 96>, 2> front{};
  uint32_t seed_;
  double remainder = 0;
  void locate();
  void plan(int i);
  void fight(int i);
};
}  // namespace battle
