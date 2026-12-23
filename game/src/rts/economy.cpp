#include "world.hpp"
#include <format>

namespace battle::rts {
using enum Kind;

void World::updateStock(){
  // Prices gradually return to equilibrium across the shared market.
  if(tick%(15*tickRate)==0)for(int i=0;i<3;i++){
    int target=Stock{62,71,88,0}[i];
    rates[i]+=(target>rates[i])-(target<rates[i]);
  }
  for(int id:structures){
    auto& b=objects[id];
    if(!b.alive() || !b.complete())continue;
    if(!b.queue.empty())produce(b);
    if(!managed&&b.kind==Farm)b.amount=std::min(1000,b.amount+1);
    if(garrisonLimit(b.kind)){
      if(tick%tickRate==0)for(int uid:b.sheltered){
        auto& u=objects[uid];u.hp=std::min(u.maxHp,u.hp+3);
      }
      attack(b);
    }
  }
}
void World::produce(Object& site){
  auto& item=site.queue.front();
  auto& side=sides[site.owner];
  if(item.unit!=Kind::Count && side.population+population(item.unit)>std::min(config.limit,side.capacity))return;
  if(--item.remaining>0)return;
  if(item.unit!=Kind::Count){
    side.reserved-=population(item.unit);
    finishUnit(site,item.unit);
  }else{
    const unsigned bit=1u<<int(item.upgrade);
    side.upgrades|=bit;side.pending&=~bit;
    notify(site.owner,std::format("{} complete.",tech(item.upgrade).name),site.p);
  }
  site.queue.erase(site.queue.begin());
}
Point World::nearby(Point origin,float radius,int salt)const{
  for(int i=0;i<80;i++){
    float angle=i*2.39996f+salt*.538f;
    Point pos=clampToMap(origin+Point{steady::sin(angle),steady::cos(angle)}*(radius+i*.072f),1.51f);
    if(!nav.clear(pos))continue;
    bool free=true;
    space.around(pos,2,[&](int id){if((objects[id].p-pos).sq()<sq(objects[id].radius()+.51f))free=false;});
    if(free)return pos;
  }
  return origin;
}
void World::finishUnit(Object& b,Kind k){
  int owner=b.owner;
  auto& side=sides[owner];
  int id=spawn(k,owner,nearby(b.p,b.radius()+1.f,tick+b.id));
  if(!id)return;
  ++side.trained;
  auto& u=objects[id];
  u.angle=u.lastAngle=steady::atan2(u.p.x-b.p.x,u.p.z-b.p.z);
  if(k==Trader)u.home=b.id;
  if(b.hasRally){
    auto order=valid(b.rallyId)?target(u,objects[b.rallyId]):Order{military(k)?Task::AttackMove:Task::Move,0,b.rally};
    issue(u,order);
  }else if(k==Trader){
    int post=nearest(-1,u.p,Post);
    if(post)issue(u,{Task::Trade,post,objects[post].p});
  }
}
void World::complete(Object& b){
  auto& side=sides[b.owner];
  b.built=spec(b.kind).seconds*tickRate*100;
  if(b.kind==Pasture||b.kind==Farm)changed=true;
  side.capacity+=beds(b.kind);++side.raised;
  if(b.kind==Town&&!valid(side.base)){side.base=b.id;side.capital=b.p;}
  effect(Effect::Construction,b);
  if(!bandit(b.owner)&&!barrier(b.kind))notify(b.owner,std::format("{} completed.",name(b.kind,faction(b.owner))),b.p);
}
void World::construct(Object& u,int bonus){
  if(!valid(u.order.target)){next(u);return;}
  auto& b=objects[u.order.target];
  if(!approach(u,b,drive::buildReach))return;
  auto& side=sides[u.owner];
  if(!b.complete()){
    float before=b.progress();
    b.built+=(faction(u.owner)==Faction::Rome?120:100)+bonus;
    if(managed&&fortification(b.kind)&&before<=.41f&&b.progress()>.41f)changed=true;
    int total=spec(b.kind).hp-spec(b.kind).hp/9;
    b.hp=std::min(b.maxHp,b.hp+int(total*b.progress())-int(total*before));
    if(b.complete())complete(b);
  }else if(b.hp<b.maxHp){
    if(!(++u.work%10)){
      bool masonry=managed&&b.kind==Wall;
      int& material=side.stock[masonry?2:1];
      if(!material){next(u);return;}
      --material;
      b.hp=std::min(b.maxHp,b.hp+(managed?repairYield(b.kind):13));
    }
  }
  if(b.complete()&&b.hp==b.maxHp){
    if(!managed && b.kind==Farm && u.pending.empty())issue(u,{Task::Gather,b.id,b.p});
    else next(u);
  }
}
int World::deposit(int player,Kind k,Point p)const{
  int best=0;float score=1e9f;
  const auto& group=k==Farm?structures:sources;
  for(int id:group){
    const auto& o=objects[id];
    if((managed&&k==Farm&&!o.amount)||o.kind!=k||!o.alive()||!o.complete()||(o.owner>=0 && o.owner!=player)||!sight[player].at(o.p))continue;
    float d=(o.p-p).sq();
    if(d<score){score=d;best=id;}
  }
  return best;
}
void World::consumeUnit(Object& node){
  if(!--node.amount && node.kind!=Farm){
    node.hp=0;node.killed=tick;changed=true;
    if(node.kind==Tree)effect(Effect::Dust,node);
  }
}
void World::gather(Object& u){
  Realm& side=sides[u.owner];
  if(u.order.task==Task::Deposit){
    if(!valid(u.order.target))u.order.target=nearestStore(u.owner,u.p);
    if(!u.order.target){next(u);return;}
    if(!approach(u,objects[u.order.target],drive::storeReach))return;
    int r=int(u.cargo);
    side.stock[r]+=u.load;
    side.collected[r]+=u.load;
    u.load=0;u.work=0;
    if(u.source && (valid(u.source)||u.pending.empty())){
      auto& source=objects[u.source];
      if(!valid(u.source))u.source=deposit(u.owner,source.kind,source.p);
      if(u.source){
        u.order={Task::Gather,u.source,objects[u.source].p};u.route.clear();
        return;
      }
    }
    next(u);return;
  }
  auto returnGoods=[&](){
    u.order={Task::Deposit,nearestStore(u.owner,u.p)};u.route.clear();u.work=0;
  };
  if(!valid(u.source)){
    if(u.load){returnGoods();return;}
    if(!u.source||!u.pending.empty()){next(u);return;}
    u.source=deposit(u.owner,objects[u.source].kind,u.p);
    u.order.target=u.source;
    if(!u.source){next(u);return;}
    u.route.clear();
  }
  const int capacity=14+(side.has(Tech::Saw)?6:0);
  auto& node=objects[u.source];
  auto r=yields(node.kind);
  if(u.load && (r!=u.cargo||u.load>=capacity)){returnGoods();return;}
  // The canopy controls resource spacing. Work at the actual trunk.
  const float reach=node.kind==Tree?.394f:node.kind==Berries?.65f:1.18f;
  if(!approach(u,node,reach))return;
  int speed=r==Resource::Stone?81:r==Resource::Gold?83:100;
  if(r==Resource::Food && side.has(Tech::Harvest))speed+=40;
  if(r==Resource::Wood && side.has(Tech::Saw))speed+=40;
  if(node.kind==Farm && config.slots[u.owner].faction==Faction::Medieval)speed+=25;
  if(node.kind==Tree && config.slots[u.owner].raiders())speed+=20;
  u.work+=speed;
  if(u.work>=900 && node.amount>0){
    u.work-=900;
    u.cargo=r;++u.load;
    consumeUnit(node);
    if(!node.alive() || u.load>=capacity)returnGoods();
  }
}
int World::caravanGold(int player,Point from,Point to)const{
  float rate=config.slots[player].faction==Faction::Greek?1.3f:1.f;
  if(sides[player].has(Tech::Caravan))rate*=1.5f;
  float d=distance(from,to);
  return int(std::max(4.f,d*(.61f+d*.003f))*rate);
}
void World::trade(Object& u){
  if(!valid(u.home))u.home=nearest(u.owner,u.p,Market);
  if(!u.home||!valid(u.order.target)||u.order.target==u.home){next(u);return;}
  auto& home=objects[u.home];
  auto& end=objects[u.order.target];
  if(!end.complete()){next(u);return;}
  if(!approach(u,u.load?home:end,drive::tradeReach))return;
  if(u.load){
    auto& side=sides[u.owner];
    side.stock[3]+=u.load;side.earned+=u.load;++side.trips;
    effect(Effect::Profit,u,u.load);
    u.load=0;
    if(!u.pending.empty())next(u);
  }else{
    u.load=caravanGold(u.owner,home.p,end.p);u.cargo=Resource::Gold;
  }
  u.route.clear();
}
} // namespace battle::rts
