#include "grazing.hpp"

namespace battle::rts {
namespace {
constexpr int perPen=7;
}
void Community::breed(int player,Point p,int age){
  if(w.sheep.size()>=256)return;
  Sheep animal;
  animal.id=nextSheep++;animal.owner=player;
  animal.born=w.tick-age;
  animal.fleece=age?100:0;
  animal.facing=animal.previousFacing=random(animal.id+418)*2*pi;
  animal.gait=animal.previousGait=random(animal.id+21u)*2*pi;
  if(age){
    animal.p=w.nearby(p,7.8f,player*32+int(w.config.seed%997));
    animal.p=grazing::patch(w,w.space,animal,animal.p);
  }else animal.p=p;
  animal.prev=animal.goal=animal.p;
  animal.next=w.tick+tickRate+animal.id%33;
  w.sheep.push_back(animal);
}
void Community::flock(){
  // Founders bring four mature sheep. Animals move between plots but can
  // grow a fleece, lamb or be shorn only in a finished pasture.
  if(w.tick%tickRate==0){
    std::erase_if(w.sheep,[&](auto& a){return w.sides[a.owner].defeated>=0;});
    for(auto& animal:w.sheep){
      if(!w.valid(animal.pen)){
        animal.pen=0;
        int least=perPen;
        for(int id:w.structures){
          auto& pen=w.objects[id];
          if(!pen.alive()||pen.owner!=animal.owner||pen.kind!=Kind::Pasture||!pen.complete())continue;
          int count=int(std::ranges::count(w.sheep,id,&Sheep::pen));
          if(count<least){animal.pen=id;least=count;}
        }
        if(animal.pen){
          auto pen=grazing::Pen(w.objects[animal.pen]);
          if(pen.clear(animal.p))grazing::headFor(animal,animal.p,Sheep::Yard::Graze,0);
          else grazing::headFor(animal,pen.outside(),Sheep::Yard::Approach,0);
        }
      }
      if(animal.yard==Sheep::Yard::Graze&&!animal.shearer&&w.tick-animal.born>=day/2)
        animal.fleece=std::min(100,animal.fleece+2);
    }
    if(w.tick%day==0)for(int id:w.structures){
      auto& pen=w.objects[id];
      if(!pen.alive()||pen.kind!=Kind::Pasture||!pen.complete())continue;
      auto& t=towns[pen.owner];
      int count=0,adults=0,eldest=0,age=0;
      for(auto& animal:w.sheep)if(animal.pen==id){
        if(animal.yard!=Sheep::Yard::Graze)continue;
        ++count;
        int days=w.tick-animal.born;
        if(days>=day)++adults;
        if(!animal.shearer&&days>age){age=days;eldest=animal.id;}
      }
      if(eldest&&count>4&&age>=4*day){
        std::erase_if(w.sheep,[&](auto& a){return a.id==eldest;});
        ++t.textiles.stock[Resource::Hide];
        t.record(w.tick,Entry::HideCured,Resource::Hide,1);
        --count;--adults;
      }
      auto& food=w.sides[pen.owner].stock[0];
      if(w.sheep.size()<256&&adults>=2&&count<perPen&&food>=int(t.adults.size())*2+2){
        food-=2;
        breed(pen.owner,pen.p,0);
        auto& lamb=w.sheep.back();
        lamb.pen=id;
        lamb.yard=Sheep::Yard::Graze;
        lamb.goal=lamb.p=lamb.prev=grazing::patch(w,w.space,lamb,pen.p,id);
        ++t.textiles.births;
        t.record(w.tick,Entry::Lamb,Resource::Food,2);
      }
    }
  }
  std::optional<Navigation> routing;
  for(auto& a:w.sheep){
    a.prev=a.p;
    a.previousFacing=a.facing;a.previousGait=a.gait;
    grazing::advance(w,w.space,a,routing);
    float size=a.size((w.tick-a.born)/float(day));
    float turn=wrap(a.facing-a.previousFacing);
    float travel=steady::hypot(distance(a.p,a.prev)/size,.308f*turn);
    a.gait=std::fmod(a.gait+travel*(2*pi/Sheep::stride),2*pi);
    a.blend();
  }
}
void Community::shear(Resident& r,Object& u){
  auto& a=r.agreement;
  auto it=std::ranges::find(w.sheep,a.craft.animal,&Sheep::id);
  if(it==w.sheep.end()||it->owner!=u.owner||it->shearer!=r.id||it->fleece<100||
     !w.valid(r.workplace)||it->pen!=r.workplace){
    cancel(r,u);return;
  }
  auto& animal=*it;
  Point side{steady::cos(animal.facing),-steady::sin(animal.facing)};
  if(dot(side,u.p-animal.p)<0)side=side*-1.f;
  auto at=animal.p+side*.76f;
  if(!u.controlled()&&(distance(u.p,at)>.28f||distance(u.p,animal.p)>.93f)){w.walk(u,at,.16f);return;}
  Point dir=animal.p-u.p;
  u.angle=steady::atan2(dir.x,dir.z);
  if(++a.progress<a.quota)return;
  animal.fleece=0;animal.shearer=0;
  u.cargo=Resource::Wool;u.load=4;
  auto& t=towns[u.owner];
  ++t.textiles.shorn;
  t.log(w.tick,r,Entry::Sheared,u.cargo,u.load);
  returnLoad(r,u);
}
} // namespace battle::rts
