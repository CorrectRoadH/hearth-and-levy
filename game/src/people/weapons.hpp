#pragma once
#include "attachments.hpp"
#include "assets.hpp"
namespace battle::people {
enum class Weapon : uint8_t { None, Sword, Axe, Spear, Bow, Pick, Hammer, Shears, Sickle, Stick, Stone };
enum class Shield : uint8_t { None, Heater, Round, Scutum, Aspis };
enum class Action : uint8_t { Ready, Fell, Mine, Build, Harvest, Haul, Push, Fight, Shear, Sow, Reap };
enum class Cargo : uint8_t { None, Fruit, Logs, Stone, Gold, Wool, Grain, Seeds };
struct Equipment {
  Weapon weapon=Weapon::None;
  Shield shield=Shield::None;
  Cargo cargo=Cargo::None;
  static Equipment infantry(int id);
  Grip grip(Action action)const;
};
class Armoury {
 public:
  void handcart(const Attachments&,Basis,float gait,Cargo load)const;
  explicit Armoury(const Assets&);
  void equip(const Attachments&, Equipment equipment, Basis root, const Motion& motion)const;
 private:
  uint32_t spear,hammer,pick,bow,arrow,quiver,string,scutum,aspis;
  uint32_t loads[7]{},stave[6],cart,wheel,strongbox,shears[2]{},sickle=0;
  uint32_t stick=0,pebble=0;

};
} // namespace battle::people
