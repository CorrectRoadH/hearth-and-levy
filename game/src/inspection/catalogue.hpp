#pragma once
#include "fitting.hpp"
#include "review.hpp"
#include "rts/loadouts.hpp"

namespace battle::rts::catalogue {
using namespace people;
enum class Study { Idle, Walk, Run, Work, Attack, Deflect, Block, Parry, Flinch, Fall };
struct Clip {
  const char *name;
  int preset;
  Study study;
  int frames;
  Strike strike = Strike::right;
  Action job = Action::Ready;
  Cargo cargo = Cargo::None;
  int sever = 0;
};
using enum Study;
inline constexpr Clip clips[]{{"rest", 0, Idle, 240},
                              {"axe-rest", 1, Idle, 180},
                              {"guard", 3, Idle, 180},
                              {"hammer-rest", 8, Idle, 120},
                              {"pick-rest", 7, Idle, 120},
                              {"bow-rest", 6, Idle, 120},
                              {"spear-rest", 5, Idle, 120},
                              {"walk", 0, Walk, 120},
                              {"run", 0, Run, 120},
                              {"march", 4, Walk, 120},
                              {"charge", 4, Run, 120},
                              {"bow-walk", 6, Walk, 120},
                              {"spear-march", 5, Walk, 120},
                              {"push", 2, Walk, 120},
                              {"carry-axe", 1, Walk, 120},
                              {"carry-pick", 7, Walk, 120},
                              {"carry-hammer", 8, Walk, 120},
                              {"basket", 1, Walk, 120, Strike::right, Action::Haul, Cargo::Fruit},
                              {"logs", 1, Walk, 120, Strike::right, Action::Haul, Cargo::Logs},
                              {"stone", 1, Walk, 120, Strike::right, Action::Haul, Cargo::Stone},
                              {"ore", 1, Walk, 120, Strike::right, Action::Haul, Cargo::Gold},
                              {"harvest", 1, Work, 99, Strike::right, Action::Harvest},
                              {"chop", 1, Work, 70},
                              {"mine", 7, Work, 70},
                              {"build", 8, Work, 50},
                              {"cut-right", 4, Study::Attack, 51},
                              {"cut-left", 4, Study::Attack, 51, Strike::left},
                              {"thrust", 4, Study::Attack, 51, Strike::thrust},
                              {"overhead", 4, Study::Attack, 51, Strike::overhead},
                              {"axe-cut", 3, Study::Attack, 51},
                              {"spear", 5, Study::Attack, 63, Strike::thrust},
                              {"axe-back", 3, Study::Attack, 51, Strike::left},
                              {"worker-defence", 1, Study::Attack, 78, Strike::right, Action::Fight},
                              {"shieldless", 3, Study::Attack, 51, Strike::right, Action::Fight},
                              {"scutum", 9, Study::Attack, 51},
                              {"bow", 6, Study::Attack, 93},
                              {"deflect", 4, Deflect, 51},
                              {"block", 4, Block, 60},
                              {"parry", 4, Parry, 60},
                              {"flinch", 4, Flinch, 60},
                              {"fall", 4, Fall, 106},
                              {"fall-forward", 4, Fall, 106, Strike::thrust},
                              {"fall-side", 4, Fall, 106, Strike::left},
                              {"left-leg", 4, Fall, 108, Strike::right, Action::Ready, Cargo::None, 4},
                              {"right-leg", 4, Fall, 108, Strike::right, Action::Ready, Cargo::None, 7},
                              {"left-arm", 4, Fall, 108, Strike::right, Action::Ready, Cargo::None, 10},
                              {"right-arm", 4, Fall, 108, Strike::right, Action::Ready, Cargo::None, 12}};
inline Loadout kit(const Clip &c) {
  auto result = Fitting::preset(c.preset);
  if (c.study != Work)
    result.action = Action::Ready;
  if (c.preset == 2)
    result.action = Action::Push;
  if (c.job == Action::Fight) {
    result.action = Action::Fight;
    result.gear.shield = Shield::None;
  } else if (c.job != Action::Ready) {
    result.action = c.job;
    result.gear = {};
    result.gear.cargo = c.cargo;
  }
  if (c.preset == 3 && c.study == Study::Attack && c.job != Action::Fight)
    result.gear.weapon = Weapon::Axe;
  return result;
}
inline void prepare(Motion &m, const Clip &c, int frame, int row) {
  float time = frame * step;
  float phase = std::clamp(float(frame) / c.frames, 0.f, 1.f);
  m.strike = c.strike;
  m.planted = c.preset == 6;
  m.phase = c.study == Study::Attack || c.study == Deflect || c.study == Work ? phase : 1.f;
  m.checked = c.study == Deflect && phase >= contact;
  m.block = c.study == Block ? std::max(0.f, .32f - time) : 0;
  m.parry = c.study == Parry ? std::max(0.f, .46f - time) : 0;
  m.flinch = c.study == Flinch ? std::max(0.f, .35f - time) : 0;
  if (c.study == Fall) {
    m.hp = 0;
    m.death = std::max(.001f, time);
    m.severed = c.sever;
  }
  m.lastFacing = m.facing = row ? pi * .5f : -.09f;
  float speed = c.study == Run ? 3.82f : c.study == Walk ? 1.52f : 0.f;
  Point forward{std::sin(m.facing), std::cos(m.facing)};
  if (c.study == Fall) {
    Point across{forward.z, -forward.x};
    m.impact = c.strike == Strike::thrust     ? forward
               : c.strike == Strike::left     ? across
               : c.sever == 4 || c.sever == 7 ? forward * .47f
                                              : forward * (-1.f);
  }
  m.velocity = forward * speed;
  if(speed>0)m.travel.advance(speed*step,step,m.scale());
  m.running = m.travel.amount*(.36f+.64f*m.travel.run);
  m.gait = speed * time / (.36f * m.scale());
  m.p = m.previous = c.study == Fall ? Point{row ? 1.88f : -1.88f, 0} : Point{row ? 1.04f : -1.37f, 0};
  // Keep the camera fixed relative to a moving actor, preserving world foot plants.
  if (speed > 0 && frame > -60)
    for (auto &f : m.feet) {
      Point delta = m.velocity * step;
      f.at = f.at - delta;
      f.start = f.start - delta;
      f.end = f.end - delta;
    }
  if (frame == -60)
    m.burden = kit(c).burden();
  stepFeet(m, frame == -60, c.preset < 3 || c.preset == 7 || c.preset == 8);
}

inline void submit(Actors &scene, const Clip &c, const Person &person, const Loadout &look, const Motion &m,
                   float t) {
  auto root = shift({m.p.x, heightAt(m.p.x, m.p.z), m.p.z}) * yaw(m.facing);
  scene.submit(person, look, m, root, t, 3, colours[0]);
  if (canUseTwoHandedWeapon(person.body) && c.study == Study::Attack && look.gear.weapon == Weapon::Bow && m.phase >= contact) {
    float elapsed = (m.phase - contact) * c.frames * step;
    if (elapsed < .5f)
      scene.flight(root, root.at({0, 1, 12}), .5f, elapsed * 2, m.scale());
  }
}
} // namespace battle::rts::catalogue
