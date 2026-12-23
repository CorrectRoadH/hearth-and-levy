#include "community.hpp"
#include "terrain.hpp"

namespace battle::rts {
namespace {
using enum Kind;
void spend(Object &u, int cost, int now) {
  u.endurance = std::max(0, u.endurance - cost);
  u.recover = now + 15;
}
} // namespace

void Community::fight(Object &u, Controller &in) {
  const bool archer = u.bow();
  const bool throwing = u.throwing();
  const bool sword = u.arms.weapon == Resource::Sword;
  const bool blocking = (in.buttons & drive::Guard) && !archer && !throwing && w.tick >= in.guardUntil;
  if ((in.pressed & drive::Attack) || (sword && (in.pressed & drive::Thrust))) {
    in.thrustQueued = sword && (in.pressed & drive::Thrust);
    in.buffered = w.tick + 3;
  }
  if (striking(u.stance)) {
    const int elapsed = w.tick - u.swing;
    if (throwing && u.stone() && !u.loosedStone && elapsed == contactTick(u)) {
      // Travel from the held pose to the actual release frame. The aim
      // remains live until then. Cancelling earlier costs no ammunition.
      const int charge = (u.preparation * drive::drawTicks + drive::heavyTicks / 2) / drive::heavyTicks;
      shoot(u, std::max(1, charge));
    } else if (!archer && !throwing && elapsed == contactTick(u)) {
      const bool heavy = u.stance == Stance::Power, bash = u.stance == Stance::Bash;
      const bool point = sword && !bash && u.strike == Strike::thrust;
      const float reach = bash ? 1.02f : w.range(u) + (point ? .29f : heavy ? .24f : .08f);
      const float breadth = point ? .145f : bash ? .28f : heavy ? .32f : .47f;
      const int target = aimedEnemy(w, u, u.angle, u.lookPitch, reach, breadth);
      if (target) {
        auto &victim = w.objects[target];
        const bool stopped = !victim.controlled() && victim.shieldCovers(u.p) &&
                             std::abs(victim.parrying - w.tick) <= 1;
        if (stopped) {
          u.checked = true;
          feedback(u, Result::Deflected);
          w.effect(Effect::Parry, victim);
        } else {
          int damage = w.damage(u, victim);
          if (heavy)
            damage = damage * 19 / 10;
          if (bash)
            damage = std::max(1, damage / 3);
          w.hits.push_back({u.id, target, damage, heavy && u.arms.weapon == Resource::Sword});
        }
      }
    }
    if (elapsed < actionTicks(u))
      return;
    u.swing = -1;
    u.loosedStone = false;
    u.pose(Stance::Ready, w.tick);
  }
  const auto strike = [&](Stance mode, Strike cut, int cost) {
    u.pose(mode, w.tick);
    u.strike = cut;
    u.swing = w.tick;
    u.loosedStone = false;
    u.delay = actionTicks(u);
    u.checked = false;
    spend(u, cost, w.tick);
  };
  if (u.stance == Stance::LetDown) {
    if (w.tick - u.stanceSince < drive::lowerTicks)
      return;
    u.pose(Stance::Ready, w.tick);
  }
  if (((archer || throwing) && (in.buttons & drive::Guard)) ||
      (u.stance == Stance::WindUp && (in.pressed & drive::Guard))) {
    in.buffered = -1;
    if (u.stance == Stance::WindUp)
      u.pose(Stance::LetDown, w.tick);
    return;
  }
  if (!u.delay && in.buffered >= w.tick && u.stance != Stance::WindUp) {
    in.buffered = -1;
    if (in.thrustQueued && sword) {
      // A timely parry leaves the opponent open. A counter still has to
      // reach its own contact frame and pass the normal line-of-sight test.
      const int cost = w.tick - u.parrying <= 7 ? 35 : 80;
      if (u.endurance >= cost)
        strike(Stance::Quick, Strike::thrust, cost);
      else
        feedback(u, Result::Exhausted);
      return;
    }
    if (blocking && u.shield() && u.endurance >= 185) {
      strike(Stance::Bash, Strike::thrust, 185);
      return;
    }
    if (u.endurance < (archer ? 90 : 65)) {
      feedback(u, Result::Exhausted);
    } else {
      u.pose(Stance::WindUp, w.tick);
      const int side = (in.buttons | in.pressed) & (drive::Left | drive::Right);
      const bool left = side == drive::Left || (side != drive::Right && in.alternate);
      u.strike = archer || u.spear() ? Strike::thrust : throwing ? Strike::overhead
                     : left ? Strike::left : Strike::right;
    }
  }
  if (u.stance == Stance::WindUp) {
    int held = w.tick - u.stanceSince;
    if (archer && held > drive::drawTicks)
      spend(u, 2, w.tick);
    if (!in.released && (in.buttons & drive::Attack) && u.endurance > 0)
      return;
    if (archer) {
      if (held >= drive::minDraw && u.endurance >= 65) {
        shoot(u, std::min(held, drive::drawTicks));
        strike(Stance::Loose, Strike::thrust, 90);
      } else
        u.pose(held ? Stance::LetDown : Stance::Ready, w.tick);
      return;
    }
    if (throwing) {
      strike(Stance::Quick, Strike::overhead, 65);
    } else if (held >= drive::heavyTicks && u.endurance >= 265) {
      strike(Stance::Power, u.spear() ? Strike::thrust : Strike::overhead, 265);
    } else {
      in.alternate = u.strike == Strike::right;
      strike(Stance::Quick, u.strike, 65);
    }
    return;
  }
  if (blocking && u.endurance >= 45 && !u.delay) {
    u.pose(Stance::Guard, w.tick);
    u.recover = std::max(u.recover, w.tick + 3);
  } else if (u.stance == Stance::Guard)
    u.pose(Stance::Ready, w.tick);
}

// Called in World::hurt after both players have taken their tick. A rear
// strike lands normally. A timed shield or sword parry can interrupt melee.
int Community::defend(Object &victim, Object &striker, int damage, bool projectile, Point release) {
  if (victim.stance != Stance::Guard || victim.endurance <= 0)
    return damage;
  const bool armed = victim.shield();
  if (armed ? !victim.shieldCovers(projectile ? release : striker.p)
            : projectile || dot((striker.p - victim.p).unit(), drive::forward(victim.angle)) < .53f)
    return damage;
  const bool blade = victim.arms.weapon == Resource::Sword;
  const bool perfect = (armed || blade) && !projectile &&
                       w.tick - victim.stanceSince <= (armed ? 3 : 2);
  const int cost = std::max(55, damage * (perfect ? 4 : armed ? 7 : 12));
  const float coverage = std::min(1.f, float(victim.endurance) / cost);
  spend(victim, cost, w.tick);
  playerView(seatOf(victim.owner)).control.stamina = victim.endurance;
  if (!victim.endurance) {
    victim.pose(Stance::Ready, w.tick);
    controllers[seatOf(victim.owner)].guardUntil = w.tick + 14;
  }
  w.effect(Effect::Parry, victim);
  if (perfect && coverage == 1) {
    victim.parrying = w.tick;
    striker.checked = true;
    striker.stagger = w.tick;
    striker.delay = std::max(striker.delay, 12);
    feedback(victim, Result::Parry);
    return 0;
  }
  feedback(victim, Result::Block);
  return std::max(0,
                  int(std::lround(damage * (1 - coverage * (armed ? (projectile ? .98f : .78f) : .46f)))));
}

void Community::shoot(Object &u, int held) {
  const bool stone = u.stone();
  const Point start = stone ? w.stoneOrigin(u) : u.p;
  const float draw = float(held) / drive::drawTicks;
  const float speed = stone ? 8.f + 7.f * draw : 13.f + 17.f * draw;
  const Point dir = drive::forward(u.angle);
  const float flatSpeed = steady::cos(u.lookPitch) * speed;
  const float limit = w.range(u) * (1.f + .1f * draw);
  float seconds = std::min(1.8f, limit / flatSpeed);
  // Keep even the last segment within the network map. The victim is
  // unknown at release. Arrow flight is resolved by the host each tick.
  for (auto [origin, axis] : {std::pair{start.x, dir.x}, std::pair{start.z, dir.z}})
    if (std::abs(axis) > .00001f)
      seconds =
          std::min(seconds, (edge - std::copysign(1.f, axis) * origin) / (std::abs(axis) * flatSpeed));
  const int ticks = std::max(1, int(seconds * tickRate));
  seconds = ticks * tickSeconds;
  const float eye = heightAt(u.p.x, u.p.z) + eyeHeight(u) +
                    (stone ? .04f + .42f * steady::sin(u.lookPitch) : -.065f);
  const float end = eye + speed * steady::sin(u.lookPitch) * seconds - 4.905f * seconds * seconds;
  Missile shot{u.owner, u.id, 0, w.tick, w.tick + ticks, w.power(u), start,
               clampToMap(start + dir * (flatSpeed * seconds)), false};
  shot.stone = stone;
  shot.draw = draw;
  shot.startHeight = eye;
  shot.endHeight = end;
  w.launch(u, shot, this);
}
} // namespace battle::rts
