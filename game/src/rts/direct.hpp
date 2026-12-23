#pragma once
#include "rules.hpp"

namespace battle::rts {
// Only button state and a look direction cross the wire. Distances, times,
// action targets and damage are always determined at the simulation tick.
namespace drive {
enum Button : int {
  Forward = 1,
  Back = 2,
  Left = 4,
  Right = 8,
  Sprint = 16,
  Attack = 32,
  Guard = 64,
  Use = 128,
  Personal = 256,
  Thrust = 512,
  Mask = 1023
};
constexpr int combat = Attack | Guard | Thrust;
constexpr float pitchLimit = 1.39f;
// A resident who was already in position must be able to continue
// working immediately after a player takes over.
constexpr float buildReach = 1.15f, storeReach = 1.18f, tradeReach = 1.4f, doorReach = 2.15f;
constexpr int full = 1000, heavyTicks = 9, drawTicks = 16, minDraw = 4, lowerTicks = 7;
constexpr int stale = 8, releaseAfter = 3 * tickRate;
inline Point forward(float yaw) {
  return {steady::sin(yaw), steady::cos(yaw)};
}
inline Point direction(float yaw, int buttons) {
  const auto ahead = forward(yaw);
  const int run = bool(buttons & Forward) - bool(buttons & Back);
  const int strafe = bool(buttons & Right) - bool(buttons & Left);
  return (ahead * float(run) - right(ahead) * float(strafe)).unit();
}
} // namespace drive
// Visible movement is public. Endurance, inputs and hit feedback stay private.
enum class Stance : uint8_t {
  Auto,
  Ready,
  Sprint,
  Guard,
  WindUp,
  Quick,
  Power,
  Bash,
  Loose,
  Work,
  LetDown,
  Count
};
inline bool striking(Stance s) {
  return s >= Stance::Quick && s <= Stance::Loose;
}
enum class Result : uint8_t {
  None,
  Hit,
  Kill,
  Deflected,
  Block,
  Parry,
  Exhausted,
  Unavailable,
  Delivered,
  Dispatched,
  NoShipment,
  Target,
  Bullseye,
  Completed,
  Exchanged,
  Count
};
struct Control {
  int resident = 0, stamina = drive::full;
  int feedback = -1;
  Result result = Result::None;
  bool operator==(const Control &) const = default;
};
struct Controller {
  int buttons = 0, received = 0, pressed = 0;
  int buffered = -1, guardUntil = 0, nextTransfer = 0, sowUntil = 0;
  float yaw = 0, pitch = 0;
  bool alternate = false, released = false, finishedUse = false, thrustQueued = false;
};
class World;
struct Object;
// The reticle may preview a worksite farther away than the hands can reach.
// Only the host evaluates a button press. An animal ID identifies a single
// fleece in the targeted yard and can never stand in for a building ID.
struct Interaction {
  int site = 0, animal = 0;
  float gap = 0, reach = 0;
  bool ready() const { return site && gap <= reach; }
};
Interaction focusAt(const World &, const Object &, float yaw, float pitch, float preview = 0);
int interaction(const World &, const Object &, float yaw, float pitch);
int aimedEnemy(const World &, const Object &, float yaw, float pitch, float reach, float breadth);
int actionTicks(const Object &);
int contactTick(const Object &);
float actionPhase(const Object &, float tick);
float raisedGuard(const Object &, float tick);
float exertion(const Object &, float tick);
float eyeHeight(const Object &);
} // namespace battle::rts
