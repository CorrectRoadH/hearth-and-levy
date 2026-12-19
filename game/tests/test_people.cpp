#include "people/character.hpp"
#include "people/rowing.hpp"
#include "rts/loadouts.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ranges>

using namespace battle;
using namespace battle::people;
using namespace battle::rts;

namespace {
void check(bool ok,const char* text){
  if(!ok){std::fprintf(stderr,"Character test failed: %s\n",text);std::exit(1);}
}
bool present(const float* j){
  return j[0]!=0||j[4]!=0||j[8]!=0;
}
bool near(V v,V w,float epsilon=.00001f){return (v-w).dot(v-w)<epsilon*epsilon;}
void rower(){
  Basis hull=shift({3,.71f,2})*yaw(-.634f)*pitch(.051f)*roll(-.016f);
  for(float size:{.88f,1.f,1.07f})for(bool moving:{false,true}){
    Motion m;
    m.stature=size;m.seed=.076f/.147f;
    V last[2]{},first[2]{};
    float deep=1,high=-1;
    for(int i=0;i<=94;++i){
      auto stroke=Rowing::stroke(float(i)/94,moving);
      iso_crowd_instance out;
      stroke.animate(m,out,hull);
      for(int side:{-1,1}){
        int n=side>0;
        Basis pin=stroke.oar(side);
        auto hand=(hull*pin).at({-side*.55f,.077f,0});
        auto upper=readPose(out.joints[n?11:9]);
        auto lower=readPose(out.joints[n?12:10]);
        check(near(upper.at({0,-.34f,0}),lower.p)&&near(lower.at({0,-.34f,0}),hand),
              "rower lost a handle or elbow");
        check(std::abs(lower.y.dot(lower.y)-size*size)<.001f,"rower overextended an arm");
        if(!i)first[n]=hand;
        if(i)check(near(last[n],hand,.061f),"oar jumped between frames");
        if(i==94)check(near(first[n],hand),"stroke loop discontinuity");
        last[n]=hand;
        auto tip=pin.at({side*1.29f,-.1806f,0});
        deep=std::min(deep,tip.y);high=std::max(high,tip.y);
      }
    }
    check(moving?deep<-.11f&&high>.185f:deep>.1f,"oar missed water or dragged during recovery");
  }
}
void equipment(const Assets& pack,Characters& wearer){
  Object o;
  o.kind=Kind::Guard;
  o.id=47;
  Person person{Body::Male,Hair::Cropped,Beard::Full,.48f,1};
  Motion m;
  person.fit(m);stepFeet(m,true);
  for(auto coat:{Resource::Count,Resource::HideCoat,Resource::Gambeson,Resource::Mail,Resource::Plate}){
    Loadout set;
    wear(set,o,Faction::Greek,{Resource::Sword,coat,false},true);
    check(set.gear.weapon==Weapon::Sword&&set.gear.shield==Shield::None,"invented stock on unshielded fighter");
    check(set.permitted(Body::Female).clothes.coat==Coat::None,"restricted coat on female rig");
    std::vector<iso_crowd_piece> parts;
    iso_crowd_instance out{};
    wearer.compose(person,set,m,{},1,0,47,{1,1,1},out,parts);
    auto count=[&](const std::string& key){return std::ranges::count(parts,pack.id(key),&iso_crowd_piece::joint);};
    check(present(out.joints[1])==(coat==Resource::Plate),"plate silhouette mismatch");
    if(coat==Resource::Count||coat==Resource::Plate)continue;
    std::string name=coat==Resource::HideCoat?"m-hide":coat==Resource::Mail?"m-mail":"m-gambeson";
    check(count(name)==1&&count(name+"-arm")==2&&count(name+"-cuff")==2&&count("m-join")==1&&
          count("m-belt")==1&&!count("m-coat0-0")&&!count("m-bib"),"wrong number of protective layers");
  }
  Loadout gear;
  wear(gear,o,Faction::Rome,{Resource::Sword,Resource::Mail,true},true);
  check(gear.gear.shield==Shield::Scutum,"lost issued shield");
  wear(gear,o,Faction::Rome,{Resource::WarSpear},true);
  check(gear.grip()==Grip::LongSpear&&gear.gear.shield==Shield::None,"two handed spear or phantom shield");
  wear(gear,o,Faction::Rome,{Resource::Bow},true);
  check(gear.grip()==Grip::Bow&&gear.gear.shield==Shield::None,"bow or phantom shield");
  wear(gear,o,Faction::Rome,{},true);
  check(gear.grip()==Grip::Fists,"unarmed resident received a weapon");
}
void raiderOutfit(const char* folder){
  Assets pack(folder,{"company","equipment","atelier","settlement","grips"});
  Characters wearer(pack);
  equipment(pack,wearer);
  Person p{Body::Male,Hair::Cropped,Beard::Full,.48f,1};
  Motion m;
  p.fit(m);
  stepFeet(m,true);
  auto look=loadout(Kind::Guard,Faction::Barbarian,7);
  Outfit wool;
  wool[people::Slot::Boots]={Quality::Sturdy,Pattern::Solid,Dye::Umber,2,Body::Male};
  wool[people::Slot::Legs]={Quality::Sturdy,Pattern::Checks,Dye::Umber,2,Body::Male};
  look.clothes.outfit=wool;
  std::vector<iso_crowd_piece> parts;
  iso_crowd_instance out{};
  auto count=[&](const char* name){
    return std::ranges::count(parts,pack.id(name),&iso_crowd_piece::joint);
  };
  for(int i=0;i<60;++i){
    m.phase=i/59.f;
    parts.clear();
    wearer.compose(p,look,m,{},1,step*i,7,{1,1,1},out,parts);
    check(count("boot2")==2&&count("trousers")==2&&count("turnshoe")==2,
          "cuirass hid the raider's own boots or legwear");
    check(present(out.joints[20])&&present(out.joints[23]),"raider lost axe or round shield during swing");
    for(const auto& part:parts)check(present(part.transform),"detached raider equipment");
  }
}
}

int main(int argc,char** argv){
  check(argc==2,"need directory of the actual runtime assets");
  rower();
  raiderOutfit(argv[1]);
  Assets assets(argv[1],{"company","equipment"});
  Characters people(assets);
  iso_crowd_instance out{},skeleton{};
  std::vector<iso_crowd_piece> parts;
  auto piece=[&](const char* key){
    auto found=std::ranges::find(parts,assets.id(key),&iso_crowd_piece::joint);
    return found==parts.end()?nullptr:found->transform;
  };
  int frames=0;
  for(Body b:{Body::Male,Body::Female}){
    Person person=b==Body::Male?Person{b,Hair::Cropped,Beard::Full,.48f,1}:
                             Person{b,Hair::Tied,Beard::None,.42f,.947f};
    const auto original=person;
    Motion m;
    person.fit(m);
    stepFeet(m,true);
    auto put=[&](const Loadout& l){
      parts.clear();
      animate(m,skeleton,1,1.f,9,l.permitted(b).grip());
      people.compose(person,l,m,{},1,1.f,9,{1,1,1},out,parts);
      ++frames;
      for(auto& part:parts){
        for(float v:part.transform)check(std::isfinite(v),"non-finite attachment");
        check(present(part.transform),"mounted on hidden transform");
      }
      for(const auto& joint:out.joints)for(float v:joint)check(std::isfinite(v),"invalid joint");
      check(person==original,"clothing changed the person");
    };
    const char* head=b==Body::Male?"m-head":"f-head";
    Loadout worker=loadout(Kind::Worker,Faction::Medieval,7,Kind::Tree,true);
    Loadout soldier=loadout(Kind::Guard,Faction::Medieval,7);
    if(b==Body::Male){
      auto raider=loadout(Kind::Guard,Faction::Barbarian,7);
      check(raider.gear.shield==Shield::Round&&raider.gear.weapon==Weapon::Axe&&
            raider.grip()==Grip::BattleAxe,"raider used the woodcutting grip");
      put(raider);
      check(present(out.joints[20])&&present(out.joints[23]),"raider lost axe or round shield");
    }
    put({});
    check(piece(head)&&piece(b==Body::Male?"m-tunic":"f-tunic")&&piece("rest-r")&&piece("rest-l"),"missing base model");
    check(!piece(b==Body::Male?"f-head":"m-head"),"two heads");
    for(auto layer:{Gloves::None,Gloves::Leather,Gloves::Gauntlets}){
      auto kit=soldier;
      kit.clothes.gloves=layer;
      kit.gear={};
      put(kit);
      for(int i:{0,1}){
        if(layer==Gloves::Gauntlets&&b==Body::Male){
          check(present(out.joints[10+2*i]),"missing gauntlet");
        }else{
          check(piece(layer!=Gloves::Leather?(i?"rest-r":"rest-l"):(i?"mitten-r":"mitten-l")),
                "empty hand hidden");
        }
      }
      for(auto w:{Weapon::Sword,Weapon::Axe,Weapon::Hammer,Weapon::Pick}){
        kit.gear={w,Shield::Heater};
        put(kit);
        Basis grip=readPose(w==Weapon::Sword?out.joints[14]:w==Weapon::Axe?out.joints[23]:
                            piece(w==Weapon::Hammer?"hammer":"pick"));
        check(grip.x.z*(w==Weapon::Hammer?-1.f:1.f)>.3f,"edge facing backwards in guard");
      }
    }
    put(worker);
    check(piece(head)&&piece("straw")&&piece("glove-l")&&!piece("hand-l"),"work clothing coverage");
    check(piece(b==Body::Male?"m-apron-l":"f-apron-l"),"missing apron");
    check(present(out.joints[23])&&!present(out.joints[14]),"wrong axe attachment");
    put(soldier);
    if(b==Body::Male)check(!piece(head)&&!piece("straw")&&parts.empty(),"hidden parts still submitted");
    else{
      check(piece(head)&&piece("f-tunic")&&piece("f-hose")&&!present(out.joints[1])&&
        !present(out.joints[2])&&!present(out.joints[10]),"restricted armour on female rig");
    }
    soldier.clothes.head=Headwear::None;
    put(soldier);
    check(piece(head)&&!present(out.joints[2])&&!present(out.joints[18])&&!present(out.joints[19]),
      "helmet removal did not restore original head");
    check((piece("beard-full")!=nullptr)==(b==Body::Male),"beard changed");
    // Move the same rig through frame-by-frame outfit changes. Check the
    // lightest and heaviest garments against every weapon and shield.
    for(int frame=0;frame<121;++frame){
      m.previous=m.p;m.velocity={.33f,2.34f};m.p=m.p+m.velocity*step;
      m.phase=frame/120.f;
      m.lastFacing=m.facing;m.facing+=.015f;
      m.running=std::sin(m.phase*pi);
      stepFeet(m,false);
      auto feet=m.feet;
      for(auto kind:{Kind::Worker,Kind::Trader,Kind::Guard,Kind::Spear,Kind::Champion,Kind::Bowman}){
        Loadout l=loadout(kind,Faction(frame%3),frame);
        for(auto weapon:{Weapon::None,Weapon::Sword,Weapon::Axe,Weapon::Bow,Weapon::Spear,Weapon::Pick,Weapon::Hammer}){
          l.gear={weapon,Shield(frame%5)};
          l.action=weapon==Weapon::Pick?Action::Mine:weapon==Weapon::Axe?Action::Fell:
                   weapon==Weapon::Hammer?Action::Build:Action::Ready;
          put(l);
          check((m.feet[0].at-feet[0].at).sq()==0 && (m.feet[1].at-feet[1].at).sq()==0,"outfit reset feet");
          auto anchored=[&](const char* name,int slot){
            const auto* v=piece(name);
            check(v&&near(readPose(v).p,readPose(skeleton.joints[slot]).p),"hand detached");
          };
          if(b==Body::Female&&(weapon==Weapon::Bow||weapon==Weapon::Spear)){
            check(!piece("bow")&&!piece("spear")&&!piece("quiver")&&!piece("arrow"),"two-handed weapon");
            continue;
          }
          if(weapon==Weapon::Spear)anchored("spear",14);
          if(weapon==Weapon::Pick)anchored("pick",14);
          if(weapon==Weapon::Hammer)anchored("hammer",14);
          if(weapon==Weapon::Bow){
            anchored("bow",13);
            check(!present(out.joints[13])&&!present(out.joints[20])&&!piece("aspis")&&!piece("scutum"),
              "shield and bow in the same hand");
            std::vector<V> tips;
            for(auto& part:parts)if(part.joint==assets.id("stave-5"))
              tips.push_back(readPose(part.transform).at({0,.12f,0}));
            check(tips.size()==2,"incomplete bow");
            int strings=0;
            for(auto& part:parts)if(part.joint==assets.id("string")){
              auto string=readPose(part.transform);
              auto tip=string.at({0,1,0});
              check(near(tip,tips[0])||near(tip,tips[1]),"loose bowstring");
              if(m.phase<contact)check(near(string.p,readPose(skeleton.joints[14]).p),"draw hand left nock");
              strings++;
            }
            check(strings==2,"missing bowstring");
          }
        }
      }
    }
  }
  // The high-population path must agree with an explicitly dressed fighter.
  for(int i=0;i<500;i++){
    Motion m; Person p; p.fit(m);m.phase=(i%101)*.01f;
    stepFeet(m,true);
    animate(m,skeleton,1,1.f,i,Equipment::infantry(i).grip(Action::Ready));
    dressInfantry(skeleton,i);
    parts.clear();
    auto l=loadout(Kind::Guard,Faction::Medieval,i);
    people.compose(p,l,m,{},1,1.f,i,{1,1,1},out,parts);
    check(parts.empty(),"unexpected batch allocations");
    check(!std::memcmp(skeleton.joints,out.joints,sizeof(out.joints)),"fighter path changed equipment");
  }
  std::printf("%d moving and static looks, both bodies, 500 fighter comparisons\n",frames);
}
