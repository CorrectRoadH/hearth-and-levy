#pragma once
#include "ledger.hpp"

namespace battle::rts {
// Armaments move as edible goods and timber do. Recipes consume raw inputs
// once, when the smith starts work. Training never invents a weapon.
struct ArmsRecipe {
  Resource good;
  int wood=0,ore=0,hide=0,cloth=0,leather=0;
  bool possible(const Realm&,const TownView&,int availableWood)const;
  void materials(Inventory&,int scale)const;
};
inline constexpr ArmsRecipe forgeList[]{
  {Resource::Sword,2,4}, {Resource::WarSpear,3,1}, {Resource::Bow,6},
  {Resource::Shield,3,1}, {Resource::HideCoat,0,0,2}, {Resource::Gambeson,0,0,0,3},
  {Resource::Mail,2,6,0,1}, {Resource::Plate,3,9,0,1,1}
};
const ArmsRecipe* armRecipe(Resource);
void foundingArms(const World&,TownView&);
Resource serviceWeapon(const Resident&,Job);
bool canEquip(people::Body,Resource);
bool canTrain(const TownView&,const Resident&,Job);
EquipmentIssue trainingDraw(const TownView&,const Resident&,Job);
void settleLoan(TownView&,Resident&,Object&,const Visit&,bool success,int tick);
void reserveIssue(TownView&,Resident&,const EquipmentIssue&,int direction);
void returnEquipment(TownView&,Resident&,Object&,int tick);
void wearOwn(TownView&,Resident&,Object&,uint32_t seed,int tick);
void applyEquipment(TownView&,Resident&,Object&,const EquipmentIssue&,int tick);
Resource forgeOrder(const TownView&,const Realm&,int availableWood,bool forced);
void orderMaterials(const TownView&,Inventory& demand,const Inventory& arrivals);
} // namespace battle::rts
