#pragma once
#include "motion.hpp"
#include <iso/iso.h>
namespace battle {
// Anatomical slots and attachment points of the original battle rig.
enum class Joint : unsigned {
  Hips, Torso, Head, LeftThigh, LeftShin, LeftFoot, RightThigh, RightShin, RightFoot,
  LeftArm, LeftForearm, RightArm, RightForearm, OffHand, MainHand, Standard, Stump, Wound,
  Sallet, Visor, Round, Mantle, Scabbard, Axe, Count
};
static_assert(unsigned(Joint::Count)==ISO_CROWD_JOINTS);
enum class Grip { Sword, Spear, Bow, Tool, Cart, BattleAxe, Pick, Mallet, LongSpear, Fists, Stick, Throw,
                  Relaxed, Chop, Mine, Hammer, Pluck, Shear, Sow, Reap, Carry, Timber, Stone, Ore };
void animate(const Motion& u, iso_crowd_instance& out, float alpha, float time, int id,
             Grip grip=Grip::Sword);
} // namespace battle
