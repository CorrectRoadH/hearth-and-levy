#pragma once
#include "community.hpp"

namespace battle::rts::grazing {
using Yard=Sheep::Yard;

// Match the pen's rails, open gate and trough in settlement/fields.py,
// including the building rotation. Keep grazing stops off the entry lane.
struct Pen {
  Point origin,forward,across;
  explicit Pen(const Object& o):origin(o.p),forward{steady::sin(o.angle),steady::cos(o.angle)},across(right(forward)){}
  Point at(float x,float z)const{return origin+across*x+forward*z;}
  Point outside()const{return at(-.34f,4.18f);}
  Point inside()const{return at(-.34f,.93f);}
  bool clear(Point p)const{
    auto d=p-origin;
    float x=dot(d,across),z=dot(d,forward);
    return std::abs(x)<1.81f&&z> -1.16f&&z<1.81f&&(x<1.294f||z<-.53f||z>1.65f);
  }
};

inline void headFor(Sheep& a,Point goal,Yard to,int next){
  a.goal=goal;
  a.yard=to;
  a.next=next;
  a.path.clear();a.path.retry=0;
}

inline Point patch(const World& w,const Neighbours& space,const Sheep& a,Point centre,int pen=0){
  // Loose sheep forage as a group, rather than choosing opposite ends of
  // the settlement every few seconds. Lambs use the adults' reserved yard.
  const auto seed=hash(a.id*913u+w.tick);
  const Point town=w.sides[a.owner].capital;
  Point best=a.p;
  float score=-1e9f;
  for(int i=0;i<24;++i){
    float theta=2*pi*random(seed)+i*2.39996f;
    float radius=std::sqrt(random(seed+i+57u));
    Point p;
    if(pen){
      auto field=Pen(w.objects[pen]);
      p=field.at(1.72f*radius*steady::cos(theta),.19f+1.3f*radius*steady::sin(theta));
      if(!field.clear(p)||((p-field.inside()).sq()<sq(.846f)))continue;
    }else{
      p=centre+Point{steady::cos(theta),steady::sin(theta)}*(radius*2.74f);
      if((p-town).sq()<sq(5.65f)||(p-town).sq()>sq(12.f))continue;
    }
    if(!w.nav.clear(p))continue;
    float rank=2.2f-std::abs(distance(a.p,p)-(pen?1.31f:1.92f))*.55f;
    for(const auto& other:w.sheep)if(other.id!=a.id){
      float separation=std::min((p-other.p).sq(),(p-other.goal).sq());
      rank-=8.f*std::max(0.f,1.17f-separation);
    }
    space.around(p,2.f,[&](int id){
      auto& o=w.objects[id];
      if(mobile(o.kind)&&(p-o.p).sq()<sq(1.23f))rank-=1.6f;
    });
    if(rank>score){score=rank;best=p;}
  }
  return best;
}

// Other animals on the way to the gate can't use the field as a shortcut.
// Only copy the routing grid when the flock actually needs a new route.
inline Navigation& routeGrid(World& w,std::optional<Navigation>& grid){
  if(!grid){
    grid.emplace(w.nav);
    for(int id:w.structures){
      const auto& o=w.objects[id];
      if(o.alive()&&o.complete()&&o.kind==Kind::Pasture)grid->obstacle(o.p,3.19f);
    }
  }
  return *grid;
}

inline void advance(World& w,const Neighbours& space,Sheep& a,std::optional<Navigation>& grid){
  if(a.shearer){a.pace=0;return;}
  if(a.pen&&!w.valid(a.pen)){
    a.pen=0;
    headFor(a,a.p,Yard::Loose,0);
  }
  bool gate=a.yard==Yard::Approach||a.yard==Yard::Enter;
  if(gate&&distance(a.p,a.goal)<.089f){
    if(a.yard==Yard::Approach){
      headFor(a,Pen(w.objects[a.pen]).inside(),Yard::Enter,0);
    }else{
      headFor(a,a.p,Yard::Graze,0);
      gate=false;
    }
  }
  if(!gate&&a.next<=w.tick){
    Point centre{};
    int count=0;
    for(auto& other:w.sheep)if(other.owner==a.owner&&other.pen==a.pen){
      centre=centre+other.p; ++count;
    }
    auto target=patch(w,space,a,centre*(1.f/count),a.pen);
    headFor(a,target,a.yard,w.tick+tickRate*(7+int(hash(a.id+w.tick)%9)));
  }
  float remaining=distance(a.p,a.goal);
  if(remaining<.07f){a.pace=0;return;}
  if(a.path.revision!=w.nav.revision()||a.path.corners.empty()){
    if(w.tick<a.path.retry)return;
    auto& nav=a.yard==Yard::Approach?routeGrid(w,grid):w.nav;
    if(!nav.find(a.p,a.goal,a.path)){
      a.path.retry=w.tick+tickRate;
      return;
    }
  }
  while(a.path.corners.size()>1&&distance(a.p,a.path.corners.back())<.17f)a.path.corners.pop_back();
  Point aim=(a.path.corners.back()-a.p).unit();
  float speed=gate?1.38f:.568f+.221f*random(a.id+55u);
  for(const auto& other:w.sheep){
    if(a.id==other.id)continue;
    auto gap=a.p-other.p;
    if(gap.sq()>sq(1.23f))continue;
    // File through one at a time. Never steer a following animal through a rail.
    if(gate&&a.pen==other.pen){
      if((a.yard==Yard::Approach&&other.yard==Yard::Enter)||
         (a.yard==other.yard&&distance(other.p,a.goal)<remaining)){
        speed*=ease((std::sqrt(gap.sq())-.859f)/.363f);
        continue;
      }
    }
    if(a.yard!=Yard::Enter&&(!gate||remaining>1.21f))
      aim=aim+gap.unit()*(2.49f*std::max(0.f,1.07f-std::sqrt(gap.sq())));
  }
  float target=steady::atan2(aim.x,aim.z);
  a.facing=wrap(a.facing+std::clamp(wrap(target-a.facing),-.114f,.114f));
  speed*=ease((steady::cos(target-a.facing)-.24f)/.76f);
  speed=std::min(speed,std::sqrt(3.6f*remaining));
  a.pace=std::clamp(speed,a.pace-.172f,a.pace+.095f);
  Point p=a.p+Point{steady::sin(a.facing),steady::cos(a.facing)}*std::min(remaining,a.pace*tickSeconds);
  if(!gate)for(const auto& other:w.sheep){
    if(a.id==other.id||(p-other.p).sq()>sq(.789f))continue;
    if((p-other.p).sq()<(a.p-other.p).sq()){
      // Pause to crop the grass instead of walking through another animal.
      headFor(a,a.p,a.yard,w.tick+tickRate*(2+a.id%3));
      a.pace=0;
      return;
    }
  }
  if((w.nav.clear(p)||!w.nav.clear(a.p))&&(a.yard!=Yard::Graze||Pen(w.objects[a.pen]).clear(p))){
    a.p=p;
  }else{
    a.path.clear();a.pace=0;
    if(!gate)a.next=w.tick+1;
  }
}
} // namespace battle::rts::grazing
