#include "community.hpp"

namespace battle::rts {
namespace {
constexpr int perPen=7;
Point grazing(Point centre,int id,int tick,float radius){
  auto seed=hash(id*913u+tick);
  float angle=random(seed)*2*pi;
  return centre+Point{std::cos(angle),std::sin(angle)}*(radius*std::sqrt(random(seed+15)));
}
}
void Community::breed(int player,Point p,int age){
  if(w.sheep.size()>=256)return;
  Sheep animal;
  animal.id=nextSheep++;animal.owner=player;
  animal.born=w.tick-age;
  animal.fleece=age?100:0;
  animal.facing=random(animal.id+418)*2*pi;
  animal.p=animal.prev=animal.goal=age?w.nearby(p,6.1f,animal.id*751):grazing(p,animal.id,w.tick,.89f);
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
        if(animal.pen)animal.next=0;
      }
      if(!animal.pen)continue;
      auto& pen=w.objects[animal.pen];
      if(distance(animal.p,pen.p)<pen.radius()&&!animal.shearer&&w.tick-animal.born>=day/2)
        animal.fleece=std::min(100,animal.fleece+2);
    }
    if(w.tick%day==0)for(int id:w.structures){
      auto& pen=w.objects[id];
      if(!pen.alive()||pen.kind!=Kind::Pasture||!pen.complete())continue;
      auto& t=towns[pen.owner];
      int count=0,adults=0,eldest=0,age=0;
      for(auto& animal:w.sheep)if(animal.pen==id){
        if(distance(animal.p,pen.p)>=pen.radius())continue;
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
        breed(pen.owner,pen.p,0);w.sheep.back().pen=id;
        ++t.textiles.births;
        t.record(w.tick,Entry::Lamb,Resource::Food,2);
      }
    }
  }
  for(auto& a:w.sheep){
    a.prev=a.p;
    if(a.shearer)continue;
    bool housed=w.valid(a.pen);
    if(a.next<=w.tick){
      if(housed)a.goal=grazing(w.objects[a.pen].p,a.id,w.tick,2.11f);
      else a.goal=w.nearby(w.sides[a.owner].capital,6.9f,a.id*317+w.tick/tickRate);
      a.next=w.tick+tickRate*(5+int(hash(a.id+w.tick)%8));
      a.path.clear();
    }
    if(distance(a.p,a.goal)<.13f)continue;
    if((a.path.revision!=w.nav.revision()||a.path.corners.empty())&&w.tick>=a.path.retry){
      if(!w.nav.find(a.p,a.goal,a.path)){a.path.retry=w.tick+tickRate;continue;}
    }
    if(a.path.corners.empty())continue;
    if(distance(a.p,a.path.corners.back())<.24f)a.path.corners.pop_back();
    Point dest=a.path.corners.empty()?a.goal:a.path.corners.back();
    Point forward=(dest-a.p).unit();
    float gap=0;
    for(auto& other:w.sheep)if(a.id!=other.id&&a.owner==other.owner&&(a.p-other.p).sq()<.74f){
      Point offset=a.p-other.p;
      forward=forward+offset.unit()*(1.68f*(.87f-std::sqrt(offset.sq())));
      gap+=1;
    }
    float goal=std::atan2(forward.x,forward.z);
    a.facing=wrap(a.facing+std::clamp(wrap(goal-a.facing),-.142f,.142f));
    float speed=(housed&&distance(a.p,w.objects[a.pen].p)>3.f?1.64f:.73f)*
      std::max(0.f,std::cos(goal-a.facing))/(1+.12f*gap);
    Point next=a.p+Point{std::sin(a.facing),std::cos(a.facing)}*(speed*tickSeconds);
    if(w.nav.clear(next)||!w.nav.clear(a.p))a.p=next;
    a.gait=std::fmod(a.gait+distance(a.p,a.prev)*7.4f,2*pi);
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
  Point side{std::cos(animal.facing),-std::sin(animal.facing)};
  if(dot(side,u.p-animal.p)<0)side=side*-1.f;
  auto at=animal.p+side*.76f;
  if(distance(u.p,at)>.28f||distance(u.p,animal.p)>.93f){w.walk(u,at,.16f);return;}
  Point dir=animal.p-u.p;
  u.angle=std::atan2(dir.x,dir.z);
  if(++a.progress<a.quota)return;
  animal.fleece=0;animal.shearer=0;
  u.cargo=Resource::Wool;u.load=4;
  auto& t=towns[u.owner];
  ++t.textiles.shorn;
  t.log(w.tick,r,Entry::Sheared,u.cargo,u.load);
  returnLoad(r,u);
}
} // namespace battle::rts
