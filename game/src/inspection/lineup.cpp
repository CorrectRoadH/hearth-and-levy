#include "rts/actors.hpp"
#include "rts/loadouts.hpp"
#include "fitting.hpp"
namespace battle::rts {
using namespace people;
using Layer=people::Slot;
Loadout Fitting::tailoringSample(int i,Body body){
  Loadout look{};
  look.clothes.belt=true;
  auto& clothes=look.clothes.outfit.emplace();
  auto q=i==0?Quality::Plain:i<5?Quality::Sturdy:Quality::Fine;
  const Dye dyes[]{Dye::Flax,Dye::Madder,Dye::Woad,Dye::Woad,Dye::Sage,Dye::Ochre,Dye::Flax,Dye::Plum,Dye::Madder,Dye::Sage};
  const Dye bottom[]{Dye::Umber,Dye::Woad,Dye::Madder,Dye::Umber,Dye::Plum,Dye::Sage,Dye::Woad,Dye::Plum,Dye::Ochre,Dye::Woad};
  if(body==Body::Male){
    const Dye coats[]{Dye::Flax,Dye::Madder,Dye::Umber,Dye::Woad,Dye::Sage,Dye::Umber,Dye::Flax,Dye::Plum,Dye::Umber,Dye::Woad};
    clothes[Layer::Hat]={q,Pattern(i%4),i==2?Dye::Sage:coats[i],uint8_t(i%3),body};
    clothes[Layer::Shirt]={q,i==2?Pattern::Solid:Pattern(i%4),coats[i],uint8_t(i%3),body};
    clothes[Layer::Legs]={q,i==3?Pattern::Stripes:Pattern::Solid,i==2?Dye::Woad:Dye::Umber,uint8_t(i%3),body};
    clothes[Layer::Boots]={q,Pattern(i%4),Dye::Umber,uint8_t(i%3),body};
    return look;
  }
  auto top=dyes[i];
  auto skirt=bottom[i];
  clothes[Layer::Hat]={q,Pattern(i%4),i==2?Dye::Flax:top,uint8_t(i%3),body};
  clothes[Layer::Shirt]={q,Pattern(i%4),top,uint8_t(i%3),body};
  clothes[Layer::Legs]={q,Pattern((i*2+i/2)%4),skirt,uint8_t(i==4?2:i%3),body};
  clothes[Layer::Boots]={q,Pattern(i%4),Dye::Umber,uint8_t(i%3),body};
  return look;
}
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
      auto set=outfit<0?(tailoring?tailoringSample(style,person.body):Fitting::preset(style)):
                tailoring&&i==1?femaleSample:view.current;
      if(tailoring&&working){
        if(activity==1){set.gear.weapon=Weapon::Shears;set.action=Action::Shear;}
        if(activity==2){set.gear.cargo=Cargo::Wool;set.action=Action::Haul;}
        if(activity==3)set.action=Action::Harvest;
        if(activity==5){set.gear.cargo=Cargo::Seeds;set.action=Action::Sow;}
        if(activity==6){set.gear.weapon=Weapon::Sickle;set.action=Action::Reap;}
        if(activity==7){set.gear.cargo=Cargo::Grain;set.action=Action::Haul;}
        if(activity==4){set.gear.weapon=Weapon::Hammer;set.action=Action::Build;}
      }
      set=set.permitted(person.body);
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
      if(tailoring&&working&&(activity==0||activity==2||activity==7)){
        auto at=pose.p;
        pose.planted=false;
        pose.burden=set.burden();
        pose.velocity=Point{std::sin(pose.facing),std::cos(pose.facing)}*(activity==0?1.84f:1.47f);
        pose.running=.36f;
        // Rebuild the same deterministic moving stance at any requested time.
        int frame=int(std::fmod(time,3.f)*60)+60;
        pose.travel.advance(std::sqrt(pose.velocity.sq())*step,step,pose.scale());
        pose.travel.phase=std::fmod(time*std::sqrt(pose.velocity.sq())/(1.36f*pose.scale()),1.f);
        pose.travel.amount=1;
        pose.travel.reach=1;
        for(int t=-frame;t<=0;t++){
          pose.p=at+pose.velocity*(t/60.f);
          stepFeet(pose,t==-frame,true);
        }
      }else stepFeet(pose,true,tailoring||style<3||style==7||style==8);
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
