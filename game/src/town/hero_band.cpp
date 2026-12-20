#include "community.hpp"

namespace battle::rts {
using enum Kind;

// The same interaction ray, obstructions, finite resources and construction
// progress apply to a person in a band. No civic contract is opened.
void Community::outlawHands(Object& u,Controller& input,bool work){
  auto& band=bands.groups[seatOf(u.owner)];
  auto end=[&](Result result){
    if(u.stance==Stance::Work){
      w.issue(u,{});
      u.pose(Stance::Ready,w.tick);
    }
    input.finishedUse=work;
    if(result!=Result::None)feedback(u,result);
  };
  if(!work)return end(Result::None);
  const int target=interaction(w,u,u.angle,u.lookPitch);
  if(!target||!w.valid(target))return end(Result::Unavailable);
  auto& site=w.objects[target];
  auto leader=std::ranges::find_if(band.people,[&](auto& m){return m.person.id==u.id;});
  if(leader==band.people.end())return end(Result::Unavailable);
  auto& bag=leader->person.possessions;
  const bool home=target==band.camp&&site.kind==Camp&&site.owner==u.owner;
  const bool wild=site.owner<0&&(site.kind==Tree||site.kind==Berries||site.kind==Rock)&&site.amount>0;
  const bool plunder=site.owner>=0&&site.owner<players&&w.enemy(u.owner,site.owner)&&
      (store(site.kind)||site.kind==Market)&&site.complete();
  if((!home&&!wild&&!plunder)||(u.load&&!(home&&site.complete())))return end(Result::Unavailable);
  if(home&&site.complete()){
    if(u.load){
      band.loot[u.cargo]+=u.load;
      u.load=0;
    }
    for(auto item:{Resource::Wood,Resource::Food}){
      band.loot[item]+=bag[item];bag[item]=0;
    }
    if(u.hp<u.maxHp&&band.loot[Resource::Food]&&w.tick>=input.nextTransfer){
      --band.loot[Resource::Food];
      u.hp=std::min(u.maxHp,u.hp+16);
      input.nextTransfer=w.tick+tickRate*4;
    }
    return end(Result::Delivered);
  }
  if(u.stance!=Stance::Work||u.order.target!=target){
    w.issue(u,{home?Task::Build:Task::Gather,target,site.p});
    u.pose(Stance::Work,w.tick);
  }
  if(home){
    const auto angle=u.angle;
    w.construct(u);
    u.angle=angle;u.velocity={};
    if(site.complete())return end(Result::Completed);
    return;
  }
  if(plunder){
    if(++u.work<2*tickRate)return;
    auto& victim=towns[site.owner];
    for(auto item:{Resource::Food,Resource::Wood,Resource::Gold}){
      auto& available=victim.balance(w.sides[site.owner],item);
      if(available<=0)continue;
      u.load=std::min(4,available);u.cargo=item;
      available-=u.load;
      victim.record(w.tick,Entry::Plundered,item,u.load);
      w.notify(site.owner,"Bandits have taken supplies.",site.p);
      return end(Result::Completed);
    }
    return end(Result::Unavailable);
  }
  const auto item=site.kind==Tree?Resource::Wood:site.kind==Rock?Resource::Stone:Resource::Food;
  if(bag[item]>=12)return end(Result::Unavailable);
  if(++u.work<(site.kind==Tree?18:site.kind==Rock?24:13))return;
  u.work=0;
  ++bag[item];
  if(!--site.amount){
    site.hp=0;site.killed=w.tick;w.changed=true;
    w.effect(Effect::Dust,site);
    if(site.kind==Tree&&w.config.map==Map::Frontier)
      coppice.push_back({site.id,w.tick+3*day+int(hash(w.config.seed+site.id*57u)%day)});
    return end(Result::Completed);
  }
  if(bag[item]==12)return end(Result::Completed);
}

// Refresh destinations a few times a second. Keep the current target and
// path while it is good, and never restart a follower's swing mid-attack.
void Community::directBand(int seat,Bandits::Band& band,Bandits::Outlaw& member,int index){
  const auto& h=camps[seat]->hero;
  auto& u=w.objects[member.person.id];
  if(!u.active()||u.controlled()||u.swing>=0)return;
  const auto& leader=w.objects[h.resident];
  const bool camp=w.valid(band.camp);
  if(!member.arrived){
    if(camp&&distance(u.p,band.site)>7.f&&w.tick-member.joined<day/2){
      if(u.order.task!=Task::Move||u.order.p!=band.site)w.issue(u,{Task::Move,0,band.site});
      u.order.passage=int8_t(member.origin);
      return;
    }
    member.arrived=true;u.order.passage=-1;
  }
  if(camp&&u.load&&w.objects[band.camp].complete()){
    if(distance(u.p,band.site)>spec(Camp).radius+1.6f){
      if(u.order.task!=Task::Move)w.issue(u,{Task::Move,0,band.site});
      return;
    }
    band.loot[u.cargo]+=u.load;
    u.load=0;
  }
  const bool follow=h.order==HeroOrder::Follow;
  auto goal=follow?leader.p:h.destination;
  if(h.order==HeroOrder::Return)goal=band.site;
  const float offset=follow?leader.angle:0.f;
  const float angle=offset+(index%2?1.f:-1.f)*(2.22f+.23f*(index%4));
  const float radius=h.order==HeroOrder::Return?spec(Camp).radius+1.2f:2.1f+.87f*(index/2);
  goal=clampToMap(goal+drive::forward(angle)*radius,1.f);
  if(!w.nav.clear(goal))goal=w.nearby(goal,1.3f,u.id);
  if(distance(u.p,goal)<1.5f){
    if(u.order.task!=Task::Guard&&!w.valid(u.enemy))w.issue(u,{Task::Guard,0,u.p});
    return;
  }
  Task task=h.order==HeroOrder::Advance||
        (follow&&distance(u.p,leader.p)<9.f)?Task::AttackMove:Task::Move;
  if(task==Task::AttackMove&&w.valid(u.enemy)&&distance(u.p,w.objects[u.enemy].p)<3.f)return;
  if(u.order.task!=task||distance(u.order.p,goal)>1.65f)w.issue(u,{task,0,goal});
  u.urgent=distance(u.p,goal)>7.f;
}
} // namespace battle::rts
