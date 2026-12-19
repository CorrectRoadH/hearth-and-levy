#include "world.hpp"
#include "homes.hpp"
#include "town/community.hpp"

namespace battle::rts {
using enum Kind;

// The navigation obstacle encloses even recessed entrances. Route to a
// clear landing first, then traverse the short private path to the door.
Point World::streetLanding(const Object& house)const{
  const auto door=homeDoor(house,config.slots[house.owner].faction);
  Point front{std::sin(house.angle),std::cos(house.angle)};
  Point across{front.z,-front.x};
  auto arrival=door+front*(house.radius()+.817f-dot(door-house.p,front));
  for(int step=0;step<15;++step){
    auto p=arrival+across*(((step+1)/2)*(step%2?-.261f:.261f));
    if(nav.clear(p))return p;
  }
  return arrival;
}
bool World::walkToDoor(Object& u,const Object& house){
  const auto door=homeDoor(house,config.slots[house.owner].faction);
  if(u.doorway!=house.id){
    auto arrival=streetLanding(house);
    if(distance(u.p,arrival)>.69f){
      walk(u,arrival,.164f);
      return false;
    }
    u.landing=arrival;u.doorway=house.id;
    u.route.clear();
  }
  auto d=door-u.p;
  if(d.sq()<sq(.106f)){u.doorway=0;u.velocity={};return true;}
  u.angle=std::atan2(d.x,d.z);
  u.velocity=d.unit()*std::min(2.12f,distance(door,u.p)*tickRate);
  return false;
}
bool World::approach(Object& u,const Object& target,float reach){
  auto delta=u.p-target.p;
  if(delta.sq()<sq(reach+target.radius())){
    u.angle=std::atan2(-delta.x,-delta.z);
    return true;
  }
  // A blocked radial goal used to snap to a neighbouring building's
  // outer wall. Pick a clear tile on the actual work perimeter instead.
  // Retain that destination through turns, even on the far side of a site.
  Point goal=target.p+delta.unit()*(target.radius()+std::min(.69f,reach*.55f));
  if(!mobile(target.kind)){
    bool onRoute=u.route.revision==nav.revision()&&!u.route.corners.empty()&&
        (u.route.goal-target.p).sq()<sq(target.radius()+reach)&&nav.clear(u.route.goal);
    if(onRoute)goal=u.route.goal;
    else if(managed){
      float angle=std::atan2(delta.x,delta.z);
      if(u.stuck>13)angle+=((tick/19+u.id)%2?1.f:-1.f)*1.18f;
      float radius=target.radius()+std::max(.16f,reach*.64f);
      for(int n=0;n<32;++n){
        float a=angle+(n%2?1.f:-1.f)*((n+1)/2)*(pi/16);
        auto p=target.p+Point{std::sin(a),std::cos(a)}*radius;
        if(!nav.clear(p))continue;
        goal=p;break;
      }
    }
  }
  walk(u,goal,managed?std::min(.09f,.15f*reach):.13f);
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
    if((target-u.p).sq()<sq(tolerance+(managed?.005f:.1f))){
      route.clear();
      return true;
    }
  }
  Point to=target-u.p;
  float speed=spec(u.kind).speed*(u.kind==Worker && u.load?.91f:1.f);
  speed*=1+.01f*u.travelBonus;
  if(u.stagger>tick-4)speed*=.52f;
  u.velocity=to.unit()*std::min(speed,distance(u.p,target)*tickRate);
  if(u.velocity.sq()>.16f)u.angle=std::atan2(to.x,to.z);
  return false;
}
void World::unit(Object& u,Community* host){
  u.prev=u.p;u.lastAngle=u.angle;
  u.velocity={};
  if(u.delay>0)--u.delay;
  if(u.endurance<drive::full&&tick>=u.recover)
    u.endurance=std::min(drive::full,u.endurance+9);
  if(u.doorway<0){
    Point d=u.landing-u.p;
    if(valid(-u.doorway)&&d.sq()>sq(.071f)){
      u.angle=std::atan2(d.x,d.z);
      u.velocity=d.unit()*std::min(2.19f,distance(u.landing,u.p)*tickRate);
      return;
    }
    u.doorway=0;
  }
  if(host&&u.controlled()){
    host->driveResident(u);
    return;
  }
  if(military(u.kind) || u.order.task==Task::Attack){
    if(attack(u))return;
  }
  if(host && (u.order.task==Task::Gather || u.order.task==Task::Deposit ||
              u.order.task==Task::Build || u.order.task==Task::Trade || u.order.task==Task::Sow || u.order.task==Task::Tend)){
    host->work(u);
    return;
  }
  switch(u.order.task){
    case Task::Sow:case Task::Tend:next(u);break;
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
        if(residence(b.kind))places=householdSize(b.kind);
        if(b.kind==Weaver||b.kind==Tannery||b.kind==Tailor)places=2;
        if(b.kind==Forge||b.kind==Barracks||b.kind==Range)places=2;
        if(b.kind==Market)places=4;
      }
      if(int(b.sheltered.size())>=places){next(u);break;}
      if(managed&&residence(b.kind)?walkToDoor(u,b):approach(u,b,1.25f)){
        u.inside=b.id;b.sheltered.push_back(u.id);
        issue(u,{});
      }
      break;
    }
    case Task::Move:case Task::AttackMove:case Task::Patrol:{
      if(managed&&hasWalls&&u.order.task==Task::AttackMove&&!u.order.sentry&&nav.separated(u.p,u.order.p)){
        // Reach sight of the perimeter even when the order came from the
        // far side of the map. A breach restores the original destination.
        walk(u,nav.stagingPoint(u.p,u.order.p),.32f);
        break;
      }
      if(u.order.raid&&valid(u.order.target)&&visible(u.owner,objects[u.order.target])){
        approach(u,objects[u.order.target],1.45f);
        break;
      }
      if(walk(u,u.order.p,.32f)||(u.stuck>25&&distance(u.order.p,u.p)<3.5f)){
        if(u.order.raid)break; // Hold the ranks until the host redirects the party.
        if(u.order.task==Task::Patrol&&u.pending.empty()){
          std::swap(u.anchor,u.order.p);u.route.clear();
        }else next(u);
      }
      break;
    }
  }
}
namespace {
// At 20 Hz this leaves room for a running step and a short sidestep.
constexpr float stride=.27f, opposing=.47f, shoulder=.29f;
struct RankContact{
  Object *a,*b;
  float gap,weight;
};
bool infantry(const Object& u){
  return military(u.kind)&&u.kind!=Ram&&!u.doorway&&!u.controlled();
}
bool inRanks(const Object& u){
  return u.enemy||u.order.task==Task::AttackMove||u.order.task==Task::Attack;
}
// A braced defender and a soldier in mid-swing give less ground.
float mobility(const Object& u){
  if(u.order.task==Task::Guard)return 0.04f;
  return u.swing>=0?0.16f:1.f;
}
}
void World::motion(){
  std::vector<RankContact> ranks;
  // Resolve neighbourhoods against the previous positions to keep both sides
  // of a collision symmetric. Static geometry stays in the navigation grid.
  for(int id:actors){
    auto& u=objects[id];
    if(!u.active())continue;
    Point push{};
    float speed=std::sqrt(u.velocity.sq());
    const bool soldier=managed&&infantry(u);
    // Include pairs that could close the gap in this tick. Ordinary
    // movement needs only the widest passing margin (.072 + .51).
    if(!u.doorway)space.contacts(u.prev,u.radius()+(soldier?opposing+2*stride:.59f),[&](int other){
      if(other==id)return;
      auto& v=objects[other];
      if(!v.active())return;
      if((v.kind==Pasture||(managed&&v.kind==Farm))&&v.complete())return;
      if(managed&&v.kind==Kind::Wall&&!v.raisedWall())return;
      bool fixed=building(v.kind);
      Point delta=u.prev-(fixed?v.p:v.prev);
      float gap=u.radius()+v.radius()+(fixed?.03f:enemy(u.owner,v.owner)?.39f:.072f);
      float d=delta.sq();
      if(soldier&&infantry(v)&&(inRanks(u)||inRanks(v))){
        float clearance=u.radius()+v.radius()+(enemy(u.owner,v.owner)?opposing:shoulder);
        if(id<other&&d<sq(clearance+2*stride))
          ranks.push_back({&u,&v,clearance,mobility(u)/(mobility(u)+mobility(v))});
        // Brake into the rank ahead while preserving lateral movement.
        if(d>.00001f&&d<sq(clearance+stride)&&dot(delta,u.velocity)<0){
          float dist=std::sqrt(d),closing=-dot(delta,u.velocity)*(tickSeconds/dist);
          float excess=closing-std::max(0.f,dist-clearance);
          if(excess>0)push=push+delta*(excess*.8f/dist);
        }
      }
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
    if(!u.doorway && !nav.clear(p) && nav.clear(u.p)){
      Point q=u.p+move;
      if(nav.clear(q))p=q;
      else if(nav.clear({p.x,u.p.z}))p={p.x,u.p.z};
      else if(nav.clear({u.p.x,p.z}))p={u.p.x,p.z};
      else p=u.p;
    }
    u.p=p;
  }
  // Solve the remaining overlaps pairwise. Alternating sweep direction
  // keeps dense ranks stable without favouring the first side deployed.
  auto adjust=[&](Object& u,Point amount){
    Point p=clampToMap(u.p+amount,1.1f);
    if((p-u.prev).sq()>sq(stride))p=u.prev+(p-u.prev).unit()*stride;
    if(nav.clear(p))u.p=p;
  };
  for(int pass=0;pass<4&&!ranks.empty();++pass){
    for(size_t index=0;index<ranks.size();++index){
      auto [a,b,gap,weight]=ranks[pass%2?ranks.size()-index-1:index];
      Point delta=a->p-b->p;
      float d=delta.sq();
      if(d>=sq(gap))continue;
      if(d<.00001f){delta={.01f,0};d=delta.sq();}
      float dist=std::sqrt(d);
      Point move=delta*(std::min(.16f,gap-dist)/dist);
      adjust(*a,move*weight);
      adjust(*b,move*(weight-1));
    }
  }
  for(int id:actors){
    auto& u=objects[id];
    if(!u.active())continue;
    if((u.p-u.prev).sq()<sq(.027f)&&u.velocity.sq()>sq(.5f)){
      if(++u.stuck%19==0)u.route.clear();
    }else u.stuck=0;
    float turn=std::clamp(wrap(u.angle-u.lastAngle),-.41f,.41f);
    if(!u.controlled())u.angle=wrap(u.lastAngle+turn);
    u.gait=std::fmod(u.gait+distance(u.p,u.prev)*4.31f,2*pi);
  }
}
} // namespace battle::rts
