#pragma once
#include "attachments.hpp"
#include "assets.hpp"
namespace battle::people {
enum class Weapon : uint8_t { None, Sword, Axe, Spear, Bow, Pick, Hammer };
enum class Shield : uint8_t { None, Heater, Round, Scutum, Aspis };
enum class Action : uint8_t { Ready, Fell, Mine, Build, Harvest, Haul, Push, Fight };
enum class Cargo : uint8_t { None, Fruit, Logs, Stone, Gold };
struct Equipment {
  Weapon weapon=Weapon::None;
  Shield shield=Shield::None;
  Cargo cargo=Cargo::None;
  static Equipment infantry(int id);
  Grip grip(Action action)const;
};
class Armoury {
 public:
  void handcart(const Attachments&,Basis,float gait)const;
  explicit Armoury(const Assets&);
  void equip(const Attachments&, Equipment equipment, Basis root, float phase, bool alive)const;
 private:
  uint32_t spear,hammer,pick,bow,arrow,quiver,string,scutum,aspis;
  uint32_t loads[4],stave[6],cart,wheel;

};
} // namespace battle::people
