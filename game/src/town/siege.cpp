#include "community.hpp"
#include "siege.hpp"

namespace battle::rts {
using enum Kind;
namespace {
constexpr int crewSize=3;
constexpr int marchLimit=Community::day;
int buildTime(){return spec(Ram).seconds*tickRate;}
}

// Train is an existing network verb. In a managed town it can purchase
// equipment only. All three occupants must already be on the town roll.
std::string Community::fitRam(int player,const Command& c){
  if(c.value!=int(Ram)||c.rate||c.serial||c.ids.size()<crewSize)
    return "Select three trained soldiers to crew a ram.";
  auto& t=towns[player];
  auto& side=w.sides[player];
  auto ids=c.ids;
  std::ranges::sort(ids);
  if(std::ranges::adjacent_find(ids)!=ids.end())return "Duplicate resident.";
  std::vector<Resident*> choices;
  for(int id:ids){
    auto* r=t.find(id);
    if(!r||!w.valid(id)||w.objects[id].owner!=player)return "Choose your own soldiers.";
    if(siegeEligible(w,*r))choices.push_back(r);
  }
  if(choices.size()<crewSize)return "Select three available, trained soldiers.";
  int site=0;
  float distanceSum=1.e9f;
  std::array<Resident*,crewSize> crew{};
  for(int id:w.structures){
    if(c.target&&id!=c.target)continue;
    const auto& b=w.objects[id];
    if(b.kind!=Armoury||b.owner!=player||!b.alive()||!b.complete()||b.amount)continue;
    auto range=[&](Resident* r){return distance(w.objects[r->id].p,b.p);};
    std::ranges::partial_sort(choices,choices.begin()+crewSize,[&](Resident* a,Resident* other){
      const float da=range(a),db=range(other);
      return da==db?a->id<other->id:da<db;
    });
    const float cost=range(choices[0])+range(choices[1])+range(choices[2]);
    if(cost>=distanceSum)continue;
    site=id;
    distanceSum=cost;
    std::copy_n(choices.begin(),crewSize,crew.begin());
  }
  if(!site)return "A completed, available armoury is needed.";
  if(!side.canPay(spec(Ram).cost))return "A ram costs "+price(spec(Ram).cost);
  if(w.objects.size()>=maxObjects)return "There is no room for another ram.";
  auto& yard=w.objects[site];
  const Point meeting=yard.street.empty()?w.nearby(yard.p,yard.radius()+1.f,site):yard.street.front();
  if(!w.nav.clear(meeting))return "The armoury entrance is blocked.";
  Route route;
  for(auto* r:crew){
    const auto& u=w.objects[r->id];
    if(!u.inside&&!w.nav.find(u.p,meeting,route,player))return "A soldier cannot reach the armoury.";
  }
  // Nothing above this point changes an appointment, purse or inventory.
  side.pay(spec(Ram).cost);
  for(int i:{1,3})t.record(w.tick,Entry::Materials,Resource(i),spec(Ram).cost[i]);
  yard.amount=buildTime();
  yard.rally=meeting;
  machines[player].push_back(site);
  for(auto* r:crew){
    auto& u=w.objects[r->id];
    interruptDuty(t,*r,u);
    r->directed=true;
    r->manualUntil=w.tick+marchLimit;
    r->post={Duty::Field,site,w.tick+marchLimit};
    w.issue(u,{Task::Move,0,meeting});
  }
  w.notify(player,"Three soldiers are assembling at the armoury.",yard.p);
  return {};
}

void Community::releaseCrew(int player,int station){
  auto& t=towns[player];
  for(auto& r:t.adults)if(r.post.duty==Duty::Field&&r.post.site==station){
    r.post={};
    r.directed=false;
    r.fieldRole=FieldRole::None;
    r.manualUntil=0;
    if(w.valid(r.id)){
      auto& u=w.objects[r.id];
      if(u.inside==station)leave(u);
      w.issue(u,{});
    }
  }
  if(w.valid(station)){
    auto& b=w.objects[station];
    if(b.kind==Armoury){
      // Only unworked inputs at a surviving station can be reclaimed.
      for(int i:{1,3}){
        const int n=spec(Ram).cost[i]*b.amount/buildTime();
        w.sides[player].stock[i]+=n;
        if(n)t.record(w.tick,Entry::Refunded,Resource(i),n);
      }
      b.amount=0;
    }else if(b.kind==Ram)w.kill(b,0);
  }
  std::erase(machines[player],station);
}

void Community::siegeWork(int player){
  auto& list=machines[player];
  for(int i=int(list.size())-1;i>=0;--i){
    const int id=list[i];
    if(!w.valid(id)){releaseCrew(player,id);continue;}
    auto& site=w.objects[id];
    std::array<Resident*,crewSize> crew{};
    int members=0;
    for(auto& r:towns[player].adults)
      if(r.post.site==id&&r.post.duty==Duty::Field&&r.directed&&w.valid(r.id)&&members<crewSize)
        crew[members++]=&r;
    if(members!=crewSize){releaseCrew(player,id);continue;}
    bool ready=true;
    for(auto* r:crew){
      auto& u=w.objects[r->id];
      if(site.kind==Armoury&&!u.inside&&!u.enemy){
        // Move may finish a shoulder width to one side of the meeting
        // point. The actual door, not a narrow circle around the shop
        // centre, determines whether a crew member can board.
        if(distance(u.p,site.rally)<1.2f&&w.nav.straight(u.p,site.rally)){
          w.issue(u,{});
          u.inside=id;
          site.sheltered.push_back(u.id);
        }else if(u.order.task==Task::Idle)w.issue(u,{Task::Move,0,site.rally});
      }
      if(u.inside==id){
        u.p=u.prev=site.p;
        u.angle=u.lastAngle=site.angle;
      }else ready=false;
    }
    if(!ready){
      if(site.kind==Ram||w.tick>=crew.front()->post.until){
        w.notify(player,"The siege detail could not assemble.",site.p);
        releaseCrew(player,id);
      }
      continue;
    }
    if(site.kind==Ram||--site.amount>0)continue;
    Point p=site.p;
    for(int n=0;n<16;++n){
      const auto candidate=w.nearby(site.p,site.radius()+1.35f,id+n);
      if(w.nav.clear(candidate,Passage::Siege)&&distance(candidate,site.p)>=site.radius()+spec(Ram).radius){
        p=candidate;
        break;
      }
    }
    if(p==site.p){site.amount=1;continue;}
    const int ram=w.spawn(Ram,player,p);
    if(!ram){site.amount=1;continue;}
    list[i]=ram;
    auto& engine=w.objects[ram];
    engine.angle=engine.lastAngle=steady::atan2(p.x-site.p.x,p.z-site.p.z);
    for(auto* r:crew){
      auto& u=w.objects[r->id];
      std::erase(site.sheltered,u.id);
      engine.sheltered.push_back(u.id);
      r->post={Duty::Field,ram};
      u.inside=ram;
      u.p=u.prev=p;
    }
    w.issue(engine,{Task::Guard,0,p});
    gatherAtFlag(engine);
    w.notify(player,"The crew is ready. Give them field orders to move the ram.",p);
  }
}
} // namespace battle::rts
