#include "rts/actors.hpp"
#include "rts/loadouts.hpp"
#include "fitting.hpp"
namespace battle::rts {
people::Loadout Fitting::preset(int style){
  using namespace people;
      auto set=loadout(Kind::Guard,Faction::Medieval,3);
      switch(style){
        case 0:set={};break;
        case 1:set=loadout(Kind::Worker,Faction::Medieval,3,Kind::Tree,true);break;
        case 2:set=loadout(Kind::Trader,Faction::Medieval,3);set.action=Action::Ready;break;
        case 3:set.clothes.head=Headwear::None;set.gear={Weapon::Sword,Shield::Heater};break;
        case 4:set.clothes.head=Headwear::Helm;set.gear={Weapon::Sword,Shield::Heater};break;
        case 5:set=loadout(Kind::Spear,Faction::Greek,3);break;
        case 6:set=loadout(Kind::Bowman,Faction::Medieval,3);break;
        case 7:set=loadout(Kind::Worker,Faction::Medieval,3,Kind::Rock,true);break;
        case 8:set=loadout(Kind::Worker,Faction::Medieval,3,Kind::House,true);break;
        case 9:set=loadout(Kind::Guard,Faction::Rome,3);set.clothes.head=Headwear::Cap;break;
      }

  return set;
}
// Show the same identity across each row. This is the live renderer and the
// same character assembly used in a match, with no review-only geometry.
iso_crowd Fitting::lineup(Actors& renderer,float time) const {
  const auto& view=*this;
  bool working=view.moving;
  using namespace people;
  renderer.begin();
  for(int i=0;i<2;++i){
    if(row>=0 && row!=i)continue;
    auto person=view.models[i];
    for(int j=0;j<(outfit>=0?1:5);++j){
      int style=outfit>=0?outfit:j;
      auto set=outfit<0?Fitting::preset(style):view.current;
      Motion pose;
      person.fit(pose);
      // Comparable silhouettes without synchronising the entire row.
      float localTime=time+random(128u+i*23u+style)*19.f;
      pose.facing=pose.lastFacing=-.178f+view.heading;
      pose.p=pose.previous={outfit<0?(j-2)*1.144f:row<0?(i-.5f)*1.41f:0.f,
                           row<0 && outfit<0?(i-.5f)*2.79f:0.f};
      // Reset only the preview's foot anchors. Varying the step target
      // with strike phase during reset used to skate the lead boot.
      pose.planted=true;
      stepFeet(pose,true,style<3||style==7||style==8);
      float duration=set.gear.weapon==Weapon::Bow?1.55f:set.gear.weapon==Weapon::Spear?1.05f:.85f;
      if(set.gear.weapon==Weapon::Axe&&set.gear.shield!=Shield::None)set.action=Action::Fight;
      if(set.gear.weapon==Weapon::Sword||set.action==Action::Fight)
        pose.strike=Strike(int(time/duration)%4);
      if(set.gear.weapon==Weapon::Spear)pose.strike=Strike::thrust;
      bool work=set.action!=Action::Ready&&set.action!=Action::Fight;
      pose.phase=working?(work?cycle(set.action,time,.5f):std::fmod(time/duration,1.f)):1.f;
      if(!working)set.action=Action::Ready;
      auto root=shift({pose.p.x,heightAt(pose.p.x,pose.p.z),pose.p.z})*yaw(pose.facing);
      renderer.submit(person,set,pose,root,localTime,3,colours[0]);
    }
  }
  return renderer.finish();
}
} // namespace battle::rts
