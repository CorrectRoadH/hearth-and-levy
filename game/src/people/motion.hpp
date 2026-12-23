#pragma once
#include "steady.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace battle {

constexpr float pi = 3.14159265f, step = 1.f / 60, contact = .58f;
struct Point {
  float x = 0, z = 0;
  bool operator==(const Point &) const = default;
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

enum class Strike { right, left, thrust, overhead };
constexpr std::array<float, 4> durations{.64f, .64f, .54f, .74f};

// Driven by the distance actually covered, independent of camera and frame rate.
// One phase is one complete left-to-left cycle, including double support.
struct Stride {
  float phase=0, amount=0, run=0, reach=1;
  void advance(float metres,float seconds,float size);
  Stride between(const Stride& next,float a) const;
};
struct Foot {
  Point previous,at,start,end;
  float progress=1, duration=.2f, lift=0,lastLift=0,turn=0,lastTurn=0,fromTurn=0,toTurn=0;
};
struct Motion {
  std::array<Foot,2> feet{};
  Stride travel{};
  bool female=false;
  int lead=0;
  float stepClock=0;
  float stature=1.f;
  float scale() const {return (.924f + .147f * seed)*stature;}
  Point p, previous, velocity;
  Point impact{}; // horizontal impulse of the final hit, in world space
  float facing = 0, lastFacing = 0, gait = 0, running = 0, stride = 0, seed = 0;
  int side = 0, wing = 0, hp = 100;
  float targetDistance=1.25f;
  float swingRoom=3.f; // usable forward space in the local combat pose
  float burden=0; // effective load for foot placement, normalised to a heavy basket
  bool sampledPhase=false; // Strategy playback already interpolates the server tick.
  bool loosedStone=false; // The host has handed the rock to projectile simulation.
  bool emptyLeft=false,emptyRight=false,planted=false;
  float hemClearance=0;
  bool selected = false, checked = false;
  int severed = 0;  // lower limb joint detached at a fatal cut
  Strike strike = Strike::right;
  // Release keeps the last held pose until the drive or follow-through
  // has taken over. Defaults preserve unassisted fight and work cycles.
  float highGuard = 0, drawLimit = 1, aimPitch = 0;
  float phase = 1, parry = 0, flinch = 0, death = 0, block = 0;
  bool alive() const { return hp > 0; }
  float duration() const { return durations[size_t(strike)] * (.93f + .14f * seed); }
};

void stepFeet(Motion& u, bool reset, bool working=false);

} // namespace battle
