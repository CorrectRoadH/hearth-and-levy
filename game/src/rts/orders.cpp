#include "world.hpp"
#include "hydrology.hpp"
#include <format>

namespace battle::rts {
using enum Kind;

void World::issue(Object& u,Order order,bool append){
  if(append && u.order.task!=Task::Idle){
    if(u.pending.size()<queueLimit)u.pending.push_back(order);
    return;
  }
  if(!append)u.pending.clear();
  if(u.doorway>0&&order.target!=u.doorway)u.doorway=-u.doorway;
  u.route.clear();u.order=order;u.enemy=0;u.swing=-1;u.loosedStone=false;
  u.anchor=u.p;u.source=0;u.work=0;u.idle=0;u.stuck=0;
  u.urgent=false;u.watchUntil=u.watchStep=0;
  if(order.task==Task::Gather)u.source=order.target;
  if(order.task==Task::Trade && !valid(u.home))u.home=nearest(u.owner,u.p,Market);
}
void World::next(Object& u){
  Order order{};
  if(!u.pending.empty()){
    order=u.pending.front();
    u.pending.erase(u.pending.begin());
  }
  u.order={};issue(u,order,true);
}
Order World::target(const Object& u,const Object& t)const{
  if(enemy(u.owner,t.owner) && u.kind!=Trader)return {Task::Attack,t.id,t.p};
  if(u.kind==Worker){
    if(resource(t.kind) && (t.owner==-1||u.owner==t.owner) && t.complete())return {Task::Gather,t.id,t.p};
    if(t.owner==u.owner && building(t.kind)){
      if(!t.complete()||t.hp<t.maxHp)return {Task::Build,t.id,t.p};
      if(store(t.kind)&&u.load)return {Task::Deposit,t.id,t.p};
    }
  }
  if(u.kind==Trader && (t.kind==Post || (t.kind==Market && allied(t.owner,u.owner) && t.id!=u.home)))
    return {Task::Trade,t.id,t.p};
  if(t.owner==u.owner && garrisonLimit(t.kind) && t.complete() && u.kind!=Ram && u.kind!=Trader)
    return {Task::Garrison,t.id,t.p};
  return {Task::Move,0,t.p};
}
bool World::canPlace(int player,Kind k,Point p,bool ai)const{
  if(!civicBuilding(k)||player<0||player>=players||!std::isfinite(p.x)||!std::isfinite(p.z))return false;
  float r=spec(k).radius;
  if(config.map==Map::Estuary&&(!landPassage(config,p,r)||onBridge(config,p)))return false;
  if(k==Wharf&&(config.map!=Map::Estuary||!mooring(config,p,12.f)))return false;
  if(std::abs(p.x)>edge-r-2||std::abs(p.z)>edge-r-2||sight[player].at(p)<2)return false;
  for(auto& o:objects){
    if(!o.id||!o.active())continue;
    if(mobile(o.kind)){
      if(!managed && o.owner==player && o.kind==Worker)continue;
      if((o.p-p).sq()<sq(r+o.radius()-.16f))return false;
      continue;
    }
    float padding=siteGap(o.kind,k,ai);
    if((o.p-p).sq()<sq(o.radius()+r+padding))return false;
    // A narrow infill site can clear the old foundations and still bury
    // a neighbour's front step. Only our own landings are always known
    // to the host and the placing player, even under fog.
    if(managed&&o.owner==player&&!o.street.empty()){
      if(Navigation::coversLanding(p,r,o.street.front()))return false;
      // A doorstep can remain clear but become a one-cell island when
      // later infill covers every exit. Reserve a short walk from each
      // private door towards its lane, including a turn at the threshold.
      if(residence(o.kind)&&!fortification(k)&&(o.street.front()-p).sq()<sq(r+3.f)){
        float remaining=1.8f;
        for(size_t i=1;i<o.street.size()&&remaining>0;++i){
          const auto from=o.street[i-1],delta=o.street[i]-from;
          const float length=distance(o.street[i],from);
          if(length<.001f)continue;
          const float span=std::min(length,remaining);
          const int steps=std::max(1,int(std::ceil(span*4)));
          for(int n=1;n<=steps;++n)
            if(Navigation::coversLanding(p,r,from+delta*(span*n/(steps*length))))return false;
          remaining-=span;
        }
      }
    }
  }
  return true;
}
int World::exchange(int r,bool buying)const{
  return buying?rates[r]+23:std::max(9,rates[r]-16);
}
std::string World::apply(int player,const Command& c){
  if(player<0||player>=players||sides[player].defeated>=0||finished())return "This match has ended.";
  if(c.verb>Verb::Formation || c.ids.size()>maxSelection||c.target<0||c.value<0||
     c.value>65535||!std::isfinite(c.p.x)||!std::isfinite(c.p.z)||std::abs(c.p.x)>edge||std::abs(c.p.z)>edge)
    return "Invalid order.";
  if(managed && c.verb!=Verb::Surrender && c.verb!=Verb::Formation && c.verb!=Verb::Go &&
     c.verb!=Verb::AttackMove && c.verb!=Verb::Target && c.verb!=Verb::Hold && c.verb!=Verb::Stop &&
     c.verb!=Verb::Patrol)return "Use the town ledger for economic orders.";
  auto& side=sides[player];
  auto own=[&](int id){return valid(id)&&objects[id].owner==player && objects[id].active();};
  if(c.verb==Verb::Surrender){lose(player);victory();return {};}
  if(c.verb==Verb::Formation){
    if(c.value>int(Formation::Loose))return "Unknown formation.";
    side.formation=Formation(c.value);
    return {};
  }
  if(c.verb==Verb::Give){
    if(c.target==player||c.target>=players||c.value>=4||!allied(player,c.target)||sides[c.target].defeated>=0)
      return "Choose a teammate.";
    if(side.stock[c.value]<100)return "Requires 100 goods.";
    side.stock[c.value]-=100;sides[c.target].stock[c.value]+=100;
    notify(c.target,std::format("{} sent 100 {}.",config.slots[player].name,name(Resource(c.value))),side.capital);
    return {};
  }
  if(c.ids.empty()||!own(c.ids.front()))return "Select one of your units.";
  auto& first=objects[c.ids.front()];
  if(building(first.kind)){
    if(c.verb==Verb::Demolish){
      if(!first.complete())side.refund(spec(first.kind).cost,80);
      kill(first,0);
      return {};
    }
    if(!first.complete())return "Construction is in progress.";
    switch(c.verb){
    case Verb::Rally:
      first.rally=c.p;first.hasRally=true;
      first.rallyId=valid(c.target)&&visible(player,objects[c.target])?c.target:0;
      return {};
    case Verb::Train:
    case Verb::Research:{
      if(first.queue.size()>=queueLimit)return "The production queue is full.";
      Product item;
      if(c.verb==Verb::Train){
        if(c.value>=kinds || !trains(first.kind,Kind(c.value)))return "This building cannot train that unit.";
        item.unit=Kind(c.value);
        if(needsCharter(item.unit)&&!side.has(Tech::Town))return "Research Town charter first.";
        if(side.population+side.reserved+population(item.unit)>std::min(config.limit,side.capacity))
          return side.capacity>=config.limit?"At the population limit.":"Build a house for more population.";
      }else{
        if(c.value>=techs||tech(Tech(c.value)).site!=first.kind)return "Research is unavailable here.";
        item.upgrade=Tech(c.value);
        if((side.upgrades|side.pending)&(1u<<c.value))return "Already researched or queued.";
        if(c.value>=int(Tech::Masonry) && !side.has(Tech::Town))return "Research Town charter first.";
      }
      if(!side.canPay(item.cost()))return "Requires "+price(item.cost());
      side.pay(item.cost());
      if(item.unit!=Kind::Count)side.reserved+=population(item.unit);
      else side.pending|=1u<<c.value;
      item.remaining=item.time();first.queue.push_back(item);
      return {};
    }
    case Verb::Cancel:{
      if(c.value>=int(first.queue.size()))return "No production in this slot.";
      auto& item=first.queue[c.value];
      side.refund(item.cost());
      if(item.unit!=Kind::Count)side.reserved-=population(item.unit);
      else side.pending&=~(1u<<int(item.upgrade));
      first.queue.erase(first.queue.begin()+c.value);
      return {};
    }
    case Verb::Evacuate:evict(first);return {};
    case Verb::Buy:case Verb::Sell:{
      if(first.kind!=Market || c.value>2)return "Select a market.";
      bool buy=c.verb==Verb::Buy;
      int gold=exchange(c.value,buy);
      if(side.stock[buy?3:c.value]<(buy?gold:100))return buy?"Not enough gold.":"Requires 100 goods.";
      side.stock[c.value]+=buy?100:-100;
      side.stock[3]+=buy?-gold:gold;
      rates[c.value]=std::clamp(rates[c.value]+(buy?4:-4),30,165);
      effect(Effect::Profit,first,buy?-gold:gold);
      return {};
    }
    default:return "Select a unit to give this order.";
    }
  }
  std::vector<int> group;
  for(int id:c.ids)if(own(id)&&mobile(objects[id].kind))group.push_back(id);
  std::ranges::sort(group);
  group.erase(std::unique(group.begin(),group.end()),group.end());
  if(c.verb==Verb::Build){
    if(c.value>int(Kind::Wall) || !building(Kind(c.value)))return "Invalid building.";
    auto k=Kind(c.value);
    if(needsCharter(k)&&!side.has(Tech::Town))return "Research Town charter first.";
    std::erase_if(group,[&](int id){return objects[id].kind!=Worker;});
    if(group.empty())return "Select a worker first.";
    if(!side.canPay(spec(k).cost))return "Requires "+price(spec(k).cost);
    if(!canPlace(player,k,c.p))return "Choose visible, clear ground.";
    int id=spawn(k,player,c.p,false);
    if(!id)return "Map object limit reached.";
    side.pay(spec(k).cost);
    objects[id].angle=objects[id].lastAngle=c.target%4*pi*.5f;
    for(int worker:group)issue(objects[worker],{Task::Build,id,c.p},c.append);
    return {};
  }
  if(c.verb==Verb::Go||c.verb==Verb::AttackMove||c.verb==Verb::Patrol){
    Point centre{};
    for(int id:group)centre=centre+objects[id].p;
    centre=centre*(1.f/group.size());
    auto forward=(c.p-centre).unit();
    if(forward.sq()<.1f)forward={1,0};
    auto axis=right(forward);
    int n=int(group.size()),columns=std::min(n,int(std::ceil(std::sqrt(n*(side.formation==Formation::Line?2.8f:1.f)))));
    if(side.formation==Formation::Column)columns=std::min(n,3);
    float gap=side.formation==Formation::Loose?1.98f:1.09f;
    int rows=(n+columns-1)/columns;
    std::stable_sort(group.begin(),group.end(),[&](int a,int b){
      const auto& first=objects[a];
      const auto& second=objects[b];
      const bool rearA=managed?first.bow():first.kind==Bowman;
      const bool rearB=managed?second.bow():second.kind==Bowman;
      if(rearA!=rearB)return !rearA;
      return dot(first.p,forward)>dot(second.p,forward);
    });
    for(int i=0;i<n;i+=columns){
      int len=std::min(n-i,columns);
      std::stable_sort(group.begin()+i,group.begin()+i+len,[&](int a,int b){
        return dot(objects[a].p,axis)<dot(objects[b].p,axis);
      });
      for(int j=0;j<len;j++){
        Point goal=clampToMap(c.p+(axis*(j-(len-1)*.5f)+forward*((rows-1)*.5f-i/columns))*gap,1.7f);
        Task task=c.verb==Verb::Go?Task::Move:c.verb==Verb::Patrol?Task::Patrol:Task::AttackMove;
        issue(objects[group[i+j]],{task,0,goal},c.append);
      }
    }
    return {};
  }
  if(c.verb==Verb::Target&&(!valid(c.target)||!visible(player,objects[c.target])))return "Target is out of sight.";
  for(int id:group){
    auto& u=objects[id];
    switch(c.verb){
      case Verb::Stop:issue(u,{});break;
      case Verb::Hold:issue(u,{Task::Guard,0,u.p});break;
      case Verb::Drop:if(u.load && u.kind==Worker)issue(u,{Task::Deposit,nearestStore(player,u.p)});break;
      case Verb::Target:if(id!=c.target)issue(u,target(u,objects[c.target]),c.append);break;
      default:return "Invalid unit order.";
    }
  }
  return {};
}
} // namespace battle::rts
