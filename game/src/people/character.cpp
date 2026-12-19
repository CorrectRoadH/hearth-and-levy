#include "character.hpp"

namespace battle::people {
Loadout Loadout::permitted(Body body)const{
  Loadout result=*this;
  auto& c=result.clothes;
  if(c.outfit&&!c.outfit->fits(body))c.outfit.reset();
  if(!canWearArmour(body)){
    if(c.coat==Coat::Plate)c.coat=Coat::None;
    if(c.head>=Headwear::Helm)c.head=Headwear::None;
    if(c.gloves==Gloves::Gauntlets)c.gloves=Gloves::None;
    if(c.cloak==Cloak::Mantle)c.cloak=Cloak::None;
    c.cuisses=c.greaves=c.sabatons=c.standard=false;
    result.gear.shield=Shield::None;
  }
  // A work axe, pick or shears are tools. The bow and military polearm
  // belong to restricted weapon sets even when shown in a resting pose.
  if(!canUseTwoHandedWeapon(body)&&(gear.weapon==Weapon::Bow||gear.weapon==Weapon::Spear)){
    result.gear.weapon=Weapon::None;
    result.action=Action::Ready;
  }
  return result;
}
void Characters::compose(const Person& person,const Loadout& requested,const Motion& motion,Basis root,
    float alpha,float time,int style,V colour,iso_crowd_instance& result,
    std::vector<iso_crowd_piece>& pieces)const{
  const auto look=requested.permitted(person.body);
  iso_crowd_instance skeleton;
  Motion pose=motion;
  if(person.body==Body::Female&&(look.clothes.outfit||look.clothes.coat==Coat::Apron))
    pose.hemClearance=look.clothes.coat==Coat::Apron?.095f:.076f;
  pose.emptyLeft=look.gear.shield==Shield::None && look.gear.weapon!=Weapon::Bow;
  pose.emptyRight=look.gear.weapon==Weapon::None;
  animate(pose,skeleton,alpha,time,style,look.grip());
  skeleton.tint[0]=colour.x;skeleton.tint[1]=colour.y;skeleton.tint[2]=colour.z;
  result=skeleton;
  Attachments a{skeleton,result,pieces};
  const bool free=look.action==Action::Ready||look.action==Action::Fight;
  a.relaxed[0]=free && look.gear.shield==Shield::None && look.gear.weapon!=Weapon::Bow;
  a.relaxed[1]=free && look.gear.weapon==Weapon::None;
  models.draw(a,person,look.clothes.coverage());
  wardrobe.dress(a,person.body,look.clothes);
  if(look.grip()==Grip::Cart&&motion.alive()){
    auto cart=scaled(root,motion.scale(),motion.scale(),motion.scale());
    armoury.handcart(a,cart,motion.gait);
  }
  auto carried=look.gear;
  if(look.grip()==Grip::Mine)carried.shield=Shield::None;
  armoury.equip(a,carried,root,motion.phase,motion.alive());
}
void dressInfantry(iso_crowd_instance& p,int id){
  const Clothing clothes=Clothing::harness(id);
  const Equipment gear=Equipment::infantry(id);
  auto move=[&](int i,int j){
    if(j>=0)std::copy_n(p.joints[i],12,p.joints[j]);
    std::fill_n(p.joints[i],12,0.f);
  };
  if(clothes.head!=Headwear::Helm)move(2,clothes.head==Headwear::Sallet?18:19);
  if(gear.shield==Shield::Round)move(13,20);
  if(gear.weapon==Weapon::Axe){move(14,23);move(22,-1);}
  if(!clothes.standard)move(15,-1);
  if(clothes.cloak!=Cloak::Mantle)move(21,-1);
}
} // namespace battle::people
