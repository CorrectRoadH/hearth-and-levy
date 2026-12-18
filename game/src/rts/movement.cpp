#include "world.hpp"

namespace battle::rts {
using enum Kind;

bool World::approach(Object& u,const Object& target,float reach){
  auto delta=u.p-target.p;
  if(delta.sq()<sq(reach+target.radius())){
    u.angle=std::atan2(-delta.x,-delta.z);
    return true;
  }
  // A stable approach side stops groups switching sides of a building repeatedly.
  Point goal=target.p+delta.unit()*(target.radius()+std::min(.69f,reach*.55f));
  if(!mobile(target.kind) && u.route.revision==nav.revision() && !u.route.corners.empty() &&
     (u.route.goal-target.p).sq()<sq(target.radius()+1.1f))goal=u.route.goal;
  walk(u,goal,.13f);
  return false;
}
bool World::walk(Object& u,Point goal,float tolerance){
  if((u.p-goal).sq()<sq(tolerance))return true;
  auto& route=u.route;
  if(route.revision!=nav.revision() || (route.goal-goal).sq()>1.f ||
      (route.corners.empty() && tick>=route.retry)){
    if(!nav.find(u.p,goal,route)){
      route.retry=tick+20+u.id%11;
      return false;
    }
  }
  if(route.corners.empty())return false;
  while(route.corners.size()>1 && distance(route.corners.back(),u.p)<.31f){
    route.corners.pop_back();
    while(route.corners.size()>1 && nav.straight(u.p,route.corners[route.corners.size()-2]))route.corners.pop_back();
  }
  Point target=route.corners.back();
  if(route.corners.size()==1){
    if((target-goal).sq()<2.f && nav.clear(goal))target=goal;
    if((target-u.p).sq()<sq(tolerance+.1f)){
      route.clear();
      return true;
    }
  }
  Point to=target-u.p;
  float speed=spec(u.kind).speed*(u.kind==Worker && u.load?.91f:1.f);
  if(u.stagger>tick-4)speed*=.52f;
  u.velocity=to.unit()*std::min(speed,distance(u.p,target)*tickRate);
  if(u.velocity.sq()>.16f)u.angle=std::atan2(to.x,to.z);
  return false;
}
void World::unit(Object& u){
  u.prev=u.p;u.lastAngle=u.angle;
  u.velocity={};
  if(u.delay>0)--u.delay;
  if(military(u.kind) || u.order.task==Task::Attack){
    if(attack(u))return;
  }
  switch(u.order.task){
    case Task::Idle:
      if((u.anchor-u.p).sq()>sq(6.f) && military(u.kind))walk(u,u.anchor,1);
      break;
    case Task::Guard:break;
    case Task::Attack:if(!valid(u.order.target))next(u);break;
    case Task::Gather:case Task::Deposit:gather(u);break;
    case Task::Build:construct(u);break;
    case Task::Trade:trade(u);break;
    case Task::Garrison:{
      if(!valid(u.order.target)){next(u);break;}
      auto& b=objects[u.order.target];
      int places=garrisonLimit(b.kind);
      if(managed&&b.complete()&&b.owner==u.owner){
        if(b.kind==House)places=4;
        if(b.kind==Forge||b.kind==Barracks||b.kind==Range||b.kind==Market)places=2;
      }
      if(int(b.sheltered.size())>=places){next(u);break;}
      if(approach(u,b,1.25f)){
        u.inside=b.id;b.sheltered.push_back(u.id);
        issue(u,{});
      }
      break;
    }
    case Task::Move:case Task::AttackMove:case Task::Patrol:{
      if(walk(u,u.order.p,.32f)||(u.stuck>25&&distance(u.order.p,u.p)<3.5f)){
        if(u.order.task==Task::Patrol&&u.pending.empty()){
          std::swap(u.anchor,u.order.p);u.route.clear();
        }else next(u);
      }
      break;
    }
  }
}
void World::motion(){
  // Resolve neighbourhoods against the previous positions to keep both sides
  // of a collision symmetric. Static geometry stays in the navigation grid.
  for(int id:actors){
    auto& u=objects[id];
    if(!u.active())continue;
    Point push{};
    float speed=std::sqrt(u.velocity.sq());
    space.around(u.prev,5.8f,[&](int other){
      if(other==id)return;
      auto& v=objects[other];
      if(!v.active())return;
      bool fixed=building(v.kind);
      Point delta=u.prev-(fixed?v.p:v.prev);
      float gap=u.radius()+v.radius()+(fixed?.03f:enemy(u.owner,v.owner)?.39f:.072f);
      float d=delta.sq();
      if(d<.00001f){delta={u.id%2?.04f:-.04f,.016f};d=delta.sq();}
      if(d<gap*gap)push=push+delta*((gap/std::sqrt(d)-1)*(fixed?.84f:.37f));
      if(!fixed && speed>1 && d<sq(gap+.51f) && dot(delta,u.velocity)<0 && allied(u.owner,v.owner)){
        Point tangent=right(u.velocity)*(1.f/speed);
        float drift=dot(tangent,delta);
        push=push+tangent*((drift<-.01f?-.034f:.034f)*(1.f-std::min(1.f,std::abs(drift)/gap)));
      }
    });
    if(push.sq()>.053f)push=push.unit()*.23f;
    Point move=u.velocity*tickSeconds;
    Point p=clampToMap(u.p+move+push,1.1f);
    if(!nav.clear(p) && nav.clear(u.p)){
      Point q=u.p+move;
      if(nav.clear(q))p=q;
      else if(nav.clear({p.x,u.p.z}))p={p.x,u.p.z};
      else if(nav.clear({u.p.x,p.z}))p={u.p.x,p.z};
      else p=u.p;
    }
    u.p=p;
    if((u.p-u.prev).sq()<sq(.027f)&&speed>.5f){
      if(++u.stuck%19==0)u.route.clear();
    }else u.stuck=0;
    float turn=std::clamp(wrap(u.angle-u.lastAngle),-.41f,.41f);
    u.angle=wrap(u.lastAngle+turn);
    u.gait=std::fmod(u.gait+distance(u.p,u.prev)*4.31f,2*pi);
  }
}
} // namespace battle::rts
