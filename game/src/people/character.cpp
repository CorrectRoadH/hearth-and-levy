#include "character.hpp"
#include "skin.hpp"
#include <stdexcept>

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
Characters::Characters(const Assets& assets):models(assets),wardrobe(assets),armoury(assets){
  if(!assets.has("grasp"))return;
  grasp[0]=assets.id("grasp");
  grasp[1]=assets.id("gloved");
  grasp[2]=assets.id("plated");
  nock=assets.id("draw-fingers");
  vambrace=assets.id("vambrace");
  forearm=assets.id("grip-forearm");
}
void Characters::compose(const Person& person,const Loadout& requested,const Motion& motion,Basis root,
    float alpha,float time,int style,V colour,iso_crowd_instance& result,
    std::vector<iso_crowd_piece>& pieces,const ViewArms* view)const{
  const auto look=requested.permitted(person.body);
  iso_crowd_instance skeleton;
  Motion pose=motion;
  if(person.body==Body::Female&&(look.clothes.outfit||look.clothes.coat==Coat::Apron))
    pose.hemClearance=look.clothes.coat==Coat::Apron?.095f:.076f;
  pose.emptyLeft=look.gear.shield==Shield::None && look.gear.weapon!=Weapon::Bow;
  pose.emptyRight=look.gear.weapon==Weapon::None;
  HandSockets palms;
  Basis body=root;
  if(view){
    palms=animateArms(pose,skeleton,*view,time,look.grip(),body);
    root=scaled(view->eye,pose.scale(),pose.scale(),pose.scale());
  }else animate(pose,skeleton,alpha,time,style,look.grip());
  skeleton.tint[0]=colour.x;skeleton.tint[1]=colour.y;skeleton.tint[2]=colour.z;
  result=skeleton;
  Attachments a{skeleton,result,pieces};
  const bool free=look.action==Action::Ready||look.action==Action::Fight;
  a.relaxed[0]=free && look.gear.shield==Shield::None && look.gear.weapon!=Weapon::Bow;
  a.relaxed[1]=free && look.gear.weapon==Weapon::None;
  if(view)for(int i:{0,1}){
    auto hand=grasp[int(look.clothes.gloves)];
    if(!hand||!palms.closed[i])continue;
    a.grasped[i]=true;
    if(look.grip()==Grip::Bow&&i&&nock)hand=nock;
    else if(i)palms.hand[i].x=palms.hand[i].x*-1.f;
    const auto lower=i?Joint::RightForearm:Joint::LeftForearm;
    if(hand==grasp[0]){
      if(!view->skin)throw std::logic_error("First-person bare hands require a wrist surface");
      a.skinned[i]=true;
      view->skin->bend(palms.hand[i],a.at(lower),a.at(i?Joint::RightArm:Joint::LeftArm),
                       person.body==Body::Female);
      continue;
    }
    if(look.clothes.gloves==Gloves::Gauntlets)a.mount(vambrace,lower);
    else{
      auto skin=a.at(lower);
      if(i)skin.x=skin.x*-1.f;
      a.mount(forearm,skin);
    }
    a.mount(hand,palms.hand[i]);
  }
  models.draw(a,person,look.clothes.coverage());
  wardrobe.dress(a,person.body,look.clothes);
  auto carried=look.gear;
  if(look.grip()==Grip::Cart&&motion.alive()){
    auto cart=scaled(body,motion.scale(),motion.scale(),motion.scale());
    armoury.handcart(a,cart,motion.gait,carried.cargo);
    carried.cargo=Cargo::None;
  }
  if(look.grip()==Grip::Mine)carried.shield=Shield::None;
  armoury.equip(a,carried,root,motion);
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
