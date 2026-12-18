#include "weapons.hpp"

namespace battle::people {
Equipment Equipment::infantry(int id){
  return {id && random(id+831)<.27f ? Weapon::Axe : Weapon::Sword,
    random(id+551)<.68f?Shield::Heater:Shield::Round};
}
Grip Equipment::grip(Action action)const{
  if(weapon==Weapon::Bow)return Grip::Bow;
  if(weapon==Weapon::Spear)return Grip::Spear;
  if(weapon==Weapon::Sword)return Grip::Sword;
  if(action==Action::Fell && weapon==Weapon::Axe)return Grip::Chop;
  if(action==Action::Mine && weapon==Weapon::Pick)return Grip::Mine;
  if(action==Action::Build && weapon==Weapon::Hammer)return Grip::Hammer;
  if(weapon==Weapon::Axe&&shield!=Shield::None)return Grip::Sword;
  if(weapon!=Weapon::None)return Grip::Tool;
  if(action==Action::Push)return Grip::Cart;
  if(action==Action::Harvest)return Grip::Pluck;
  if(action==Action::Haul)return Grip::Carry;
  return shield==Shield::None?Grip::Relaxed:Grip::Sword;
}

Armoury::Armoury(const Assets& a):spear(a.id("spear")),hammer(a.id("hammer")),pick(a.id("pick")),
  bow(a.id("bow")),arrow(a.id("arrow")),quiver(a.id("quiver")),string(a.id("string")),
  scutum(a.id("scutum")),aspis(a.id("aspis")),
  loads{a.id("fruit-basket"),a.id("logs"),a.id("stone-basket"),a.id("gold-basket")}{}

void Armoury::equip(const Attachments& a,Equipment gear,Basis root,float phase,bool alive)const{
  using enum Joint;
  if(alive && gear.cargo!=Cargo::None){
    root.p=(a.at(OffHand).p+a.at(MainHand).p)*.5f;
    a.mount(loads[unsigned(gear.cargo)-1],root);
  }
  if(gear.weapon!=Weapon::Sword)a.hide(Scabbard);
  if(gear.weapon==Weapon::Bow)gear.shield=Shield::None;
  switch(gear.shield){
    case Shield::None:a.hide(OffHand);break;
    case Shield::Round:a.route(OffHand,Round);break;
    case Shield::Scutum:a.hide(OffHand);a.mount(scutum,OffHand);break;
    case Shield::Aspis:a.hide(OffHand);a.mount(aspis,OffHand);break;
    case Shield::Heater:break;
  }
  if(gear.weapon==Weapon::Sword)return;
  if(gear.weapon==Weapon::Axe){a.route(MainHand,Axe);return;}
  a.hide(MainHand);
  switch(gear.weapon){
    case Weapon::Spear:a.mount(spear,MainHand);break;
    case Weapon::Pick:a.mount(pick,MainHand);break;
    // The flat striking face of the hammer is on -X, unlike the axe edge and pick.
    case Weapon::Hammer:a.mount(hammer,a.at(MainHand)*yaw(pi));break;
    case Weapon::Bow:{
      Basis grip=a.at(OffHand);
      Basis limbs=root*roll(.063f+.427f*(1-wave(phase,0,.41f,.898f)));
      limbs.p=grip.p;
      if(!alive)limbs=grip;
      a.mount(bow,limbs);
      a.mount(quiver,a.at(Torso)*shift({-.108f,.248f,-.208f})*roll(.475f));
      V rest=limbs.at({0,0,-.204f});
      float draw=alive?ease(phase/.29f)*(1-ease((phase-contact)/.048f)):0.f;
      V nock=rest+(a.at(MainHand).p-rest)*draw;
      for(float sign:{-1.f,1.f}){
        V end=limbs.at({0,sign*.791f,-.104f});
        V axis=end-nock;
        V x=axis.cross(limbs.x).unit();
        a.mount(string,{x,axis,x.cross(axis.unit()),nock});
      }
      if(phase<contact && alive){
        V axis=(limbs.p-nock).unit();
        V side=axis.cross(limbs.y).unit();
        a.mount(arrow,{side,axis,side.cross(axis),nock+axis*.731f});
      }
      break;
    }
    default:break;
  }
}
} // namespace battle::people
