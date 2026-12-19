#include "weapons.hpp"
#include "combat_pose.hpp"
#include "improvised.hpp"

namespace battle::people {
Equipment Equipment::infantry(int id){
  return {id && random(id+831)<.27f ? Weapon::Axe : Weapon::Sword,
    random(id+551)<.68f?Shield::Heater:Shield::Round};
}
Grip Equipment::grip(Action action)const{
  if(weapon==Weapon::Sickle)return action==Action::Reap?Grip::Reap:Grip::Tool;
  if(action==Action::Sow&&weapon==Weapon::None)return Grip::Sow;
  if(weapon==Weapon::Shears)return action==Action::Shear?Grip::Shear:Grip::Tool;
  if(weapon==Weapon::Stick)return Grip::Stick;
  if(weapon==Weapon::Stone)return Grip::Throw;
  if(weapon==Weapon::Bow)return Grip::Bow;
  if(weapon==Weapon::Spear)return shield==Shield::None&&action==Action::Fight?Grip::LongSpear:Grip::Spear;
  if(weapon==Weapon::Sword)return Grip::Sword;
  if(action==Action::Fell && weapon==Weapon::Axe&&shield==Shield::None)return Grip::Chop;
  if(action==Action::Mine && weapon==Weapon::Pick)return Grip::Mine;
  if(action==Action::Build && weapon==Weapon::Hammer)return Grip::Hammer;
  if(weapon==Weapon::Axe&&(shield!=Shield::None||action==Action::Fight))return Grip::BattleAxe;
  if(weapon==Weapon::Pick)return Grip::Pick;
  if(weapon==Weapon::Hammer)return Grip::Mallet;
  if(weapon!=Weapon::None)return Grip::Tool;
  if(action==Action::Fight&&shield==Shield::None)return Grip::Fists;
  if(action==Action::Push)return Grip::Cart;
  if(action==Action::Harvest)return Grip::Pluck;
  if(action==Action::Haul){
    if(cargo==Cargo::Logs)return Grip::Timber;
    if(cargo==Cargo::Stone)return Grip::Stone;
    if(cargo==Cargo::Gold)return Grip::Ore;
    return Grip::Carry;
  }
  return shield==Shield::None?Grip::Relaxed:Grip::Sword;
}

Armoury::Armoury(const Assets& a):spear(a.id("spear")),hammer(a.id("hammer")),pick(a.id("pick")),
  bow(a.id("bow")),arrow(a.id("arrow")),quiver(a.id("quiver")),string(a.id("string")),
  scutum(a.id("scutum")),aspis(a.id("aspis")),
  loads{a.id("fruit-basket"),a.id("logs"),a.id("stone-basket"),a.id("gold-basket")},
  cart(a.id("handcart")),wheel(a.id("wheel")),strongbox(a.id("strongbox")){
  if(a.has("rough-stick"))stick=a.id("rough-stick");
  if(a.has("thrown-stone"))pebble=a.id("thrown-stone");
  if(a.has("wool-basket")){
    loads[4]=a.id("wool-basket");
    shears[0]=a.id("shear-l");shears[1]=a.id("shear-r");
  }
  if(a.has("sickle")){
    loads[5]=a.id("grain-sack");loads[6]=a.id("seed-pouch");sickle=a.id("sickle");
  }
  for(int i=0;i<6;i++)stave[i]=a.id("stave-"+std::to_string(i));
}

void Armoury::handcart(const Attachments& a,Basis root,float gait,Cargo load)const{
  a.mount(cart,root);
  // Only the owner knows the contents. Two closed chests are also the
  // default for valuables and for cloth or finished goods on the road.
  if(load==Cargo::Logs){
    for(auto p:{V{-.165f,.563f,1.05f},V{.165f,.564f,1.059f},V{0,.739f,1.08f}})
      a.mount(loads[1],scaled(root*shift(p)*yaw(pi*.5f),.852f,.99f,.97f));
  }else if(load!=Cargo::None&&loads[unsigned(load)-1]){
    for(float x:{-1.f,1.f})for(float z:{-1.f,1.f}){
      auto bed=root*shift({x*.168f,load==Cargo::Grain?.671f:.653f,1.06f+z*.204f});
      a.mount(loads[unsigned(load)-1],scaled(bed*yaw(.14f*x*z+(x*z>0?pi:0.f)),.708f,.948f,.981f));
    }
  }else{
    for(float sign:{-1.f,1.f})
      a.mount(strongbox,root*shift({0,.501f,1.06f+.207f*sign}));
  }
  for(float s:{-1.f,1.f})
    a.mount(wheel,root*shift({s*.444f,.36f,1.06f})*pitch(gait));
}

void Armoury::equip(const Attachments& a,Equipment gear,Basis root,const Motion& motion)const{
  const float phase=motion.phase;
  const bool alive=motion.alive();
  using enum Joint;
  if(alive && gear.cargo!=Cargo::None){
    root.p=(a.at(OffHand).p+a.at(MainHand).p)*.5f;
    if(gear.cargo==Cargo::Logs)root.p=root.at({0,.073f,0});
    if(gear.cargo==Cargo::Seeds)
      root.p=a.at(OffHand).p+root.dir({-.125f,-.017f,.021f});
    if(auto mesh=loads[unsigned(gear.cargo)-1])a.mount(mesh,root);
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
    case Weapon::Stick:if(stick)a.mount(stick,MainHand);break;
    case Weapon::Stone:
      // Seat the long side against the index finger and thumb, with the
      // exposed crown above the knuckles instead of buried in the palm.
      if(pebble&&stoneInHand(motion))a.mount(pebble,a.at(MainHand)*shift({0,.022f,0}));
      break;
    case Weapon::Sickle:if(sickle)a.mount(sickle,MainHand);break;
    case Weapon::Shears:{
      const float open=alive?.5f+.5f*std::cos(phase*4*pi):0.f;
      for(int i=0;i<2;i++){
        Basis spring=a.at(MainHand)*shift({0,-.063f,0});
        if(shears[i])a.mount(shears[i],spring*roll((i?1.f:-1.f)*.062f*open));
      }
      break;
    }
    case Weapon::Spear:a.mount(spear,MainHand);break;
    case Weapon::Pick:a.mount(pick,MainHand);break;
    // The flat striking face of the hammer is on -X, unlike the axe edge and pick.
    case Weapon::Hammer:a.mount(hammer,a.at(MainHand)*yaw(pi));break;
    case Weapon::Bow:{
      Basis grip=a.at(OffHand);
      float open=bowOpen(phase,motion.drawLimit);
      Basis limbs=a.grasped[0]?grip:root*pitch(-motion.aimPitch*open)*roll(.44f-.402f*open);
      limbs.p=grip.p;
      if(!alive)limbs=grip;
      a.mount(bow,limbs);
      a.mount(quiver,a.at(Torso)*shift({-.108f,.248f,-.208f})*roll(.475f));
      V shelf=a.grasped[0]?limbs.at({-.025f,.061f,0}):limbs.p;
      V rest=shelf+limbs.dir({0,0,-.2f});
      float pull=alive?1-ease((phase-contact)/.036f)+ease((phase-.924f)/.076f):0.f;
      V nock=rest+(a.at(MainHand).p-rest)*pull;
      if(a.grasped[0]&&phase>=contact&&phase<contact+.036f){
        // The serving clears the side of the cheek before the stave
        // levels. Let the short lateral oscillation die at brace height.
        nock=nock-limbs.x*(.072f*wave(1.f-pull,0,.32f,.89f)*ease(motion.drawLimit/(contact-.028f)));
      }
      V delta=shelf-nock;
      float distance=std::sqrt(delta.dot(delta)/limbs.y.dot(limbs.y));
      // Angles solved for a half-string of 804 mm, six 120 mm stave
      // sections and a recurved tip. No stretching the handgrip.
      constexpr float angles[]{.4612f,.4988f,.5451f,.597f,.6529f,.7119f,.7734f,
                                .8374f,.9037f,.9724f,1.0436f,1.1177f,1.1949f};
      float index=std::clamp((distance-.2f)*20.f,0.f,11.999f);
      int j=int(index);
      float bend=std::lerp(angles[j],angles[j+1],index-j);
      for(float sign:{-1.f,1.f}){
        V end=limbs.at({0,sign*.1f,0});
        Basis half=limbs*roll(sign<0?pi:0);
        for(int i=0;i<6;i++){
          Basis section=half*pitch(-bend*(i+.5f)/6+(i==5?.18f:0.f));
          section.p=end;
          a.mount(stave[i],section);
          end=section.at({0,.12f,0});
        }
        V axis=end-nock;
        V x=axis.cross(limbs.x).unit();
        // A close linen serving is about 2 mm across. The field model
        // uses a heavier line so it stays visible from above.
        const float thickness=a.grasped[0]?.54f:1.f;
        a.mount(string,{x*thickness,axis,x.cross(axis.unit())*thickness,nock});
      }
      if(alive && (phase<contact || phase>.955f)){
        V axis=delta.unit();
        V side=axis.cross(limbs.y).unit();
        a.mount(arrow,{side,axis,side.cross(axis),nock+axis*.731f});
      }
      break;
    }
    default:break;
  }
}
} // namespace battle::people
