#include "loadouts.hpp"
namespace battle::rts {
using namespace people;

Loadout loadout(Kind role,Faction faction,int style,Kind target,bool working,bool carrying,bool attacking){
  Loadout set;
  auto& c=set.clothes;
  if(role==Kind::Worker){
    c.head=Headwear::Straw;
    c.coat=Coat::Apron;
    c.belt=true;
    c.gloves=Gloves::Leather;
    if(attacking){
      set.gear.weapon=Weapon::Axe;
      set.action=Action::Fight;
    }else if(carrying&&!working){
      set.action=Action::Haul;
    }else if(target==Kind::Tree){
      set.gear.weapon=Weapon::Axe;
      if(working)set.action=Action::Fell;
    }else if(target==Kind::Rock||target==Kind::Ore){
      set.gear.weapon=Weapon::Pick;
      if(working)set.action=Action::Mine;
    }else if(target==Kind::Berries||target==Kind::Farm){
      if(working)set.action=Action::Harvest;
    }else if(target!=Kind::Count){
      set.gear.weapon=Weapon::Hammer;
      if(working)set.action=Action::Build;
    }
    return set;
  }
  if(role==Kind::Trader){
    c.shirt=Shirt::Russet;
    c.belt=true;
    c.head=Headwear::Cap;
    c.cloak=Cloak::Cape;
    set.action=Action::Push;
    return set;
  }
  c=Clothing::harness(style);
  set.gear=Equipment::infantry(style);
  if(faction==Faction::Barbarian){
    // Axe and round shield already have a dedicated fighting grip.
    // Keep the issued cuirass, with wool trousers and leather boots.
    c.head=Headwear::Helm;
    c.cuisses=c.greaves=c.sabatons=false;
    c.cloak=Cloak::Mantle;
    c.gloves=Gloves::Leather;
    set.gear={Weapon::Axe,Shield::Round};
  }
  if(role==Kind::Bowman){
    set.gear={Weapon::Bow,Shield::None};
    c.standard=false;c.cloak=Cloak::None;
  }else{
    if(role==Kind::Spear)set.gear.weapon=Weapon::Spear;
    if(faction==Faction::Rome)set.gear.shield=Shield::Scutum;
    if(faction==Faction::Greek)set.gear.shield=Shield::Aspis;
  }
  return set;
}

void wear(Loadout& look,const Object& person,Faction faction,const Arms& issued,bool draw){
  auto& c=look.clothes;
  if(c.coat>=Coat::Plate)c={};
  c.outfit=person.outfit;
  if(issued.coat==Resource::Plate){
    c=Clothing::harness(person.id);
    c.outfit=person.outfit;
    c.standard=c.standard&&military(person.kind)&&!person.bow()&&!person.spear();
    if(faction==Faction::Barbarian)c.head=Headwear::Helm;
    if(issued.weapon==Resource::Bow)c.cloak=Cloak::None;
  }else if(protective(issued.coat)){
    c.coat=issued.coat==Resource::HideCoat?Coat::Hide:
           issued.coat==Resource::Gambeson?Coat::Gambeson:Coat::Mail;
    c.belt=true;
    c.cloak=Cloak::None;
  }
  if(!draw)return;
  look.action=Action::Fight;
  look.gear={};
  if(issued.weapon==Resource::Sword){
    look.gear.weapon=Weapon::Sword;
    if(issued.shield)
      look.gear.shield=faction==Faction::Rome?Shield::Scutum:faction==Faction::Greek?Shield::Aspis:
                       faction==Faction::Barbarian?Shield::Round:Equipment::infantry(person.id).shield;
  }else if(issued.weapon==Resource::WarSpear)look.gear.weapon=Weapon::Spear;
  else if(issued.weapon==Resource::Bow)look.gear.weapon=Weapon::Bow;
  else if(issued.weapon==Resource::Stick)look.gear.weapon=Weapon::Stick;
  else if(issued.weapon==Resource::Pebble)look.gear.weapon=Weapon::Stone;
}

float cycle(Action action,float time,float seed){
  float duration=action==Action::Sow?1.f:action==Action::Reap?1.232f:action==Action::Shear?1.21f:action==Action::Harvest?1.65f:action==Action::Build?.833f:1.17f;
  return std::fmod(time/(duration*(.953f+.094f*seed))+seed,1.f);
}
} // namespace battle::rts
