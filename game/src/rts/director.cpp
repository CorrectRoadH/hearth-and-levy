#include "world.hpp"
#include <array>
namespace battle::rts {
using enum Kind;

// The computer issues the same orders as a remote player. All its costs,
// queues, construction workers and supply checks go through World::apply.
void World::ai(int player){
  Realm& realm=sides[player];
  auto& seat=config.slots[player];
  const bool easy=seat.seat==Seat::Easy,hard=seat.seat==Seat::Hard;
  auto& wallet=realm.stock;
  Point home=realm.capital;
  int base=realm.base;
  if(!valid(base))return;
  std::array<int,kinds> total{},done{},site{};
  std::array<int,4> assigned{};
  std::vector<int> workers,army,builders;
  std::vector<int> incomplete;
  int populationWanted=easy?13:hard?27:21;
  auto order=[&](int id,Verb v,int value=0,int target=0,Point p={}){return apply(player,{v,value,target,p,{id}}).empty();};
  for(int id:structures){
    auto& b=objects[id];
    if(b.owner!=player||!b.alive())continue;
    ++total[int(b.kind)];
    if(!b.complete()){incomplete.push_back(id);continue;}
    ++done[int(b.kind)];
    for(auto& item:b.queue)if(item.unit!=Kind::Count)++total[int(item.unit)];
    if(!site[int(b.kind)]||b.queue.size()<objects[site[int(b.kind)]].queue.size())site[int(b.kind)]=id;
    if(!b.sheltered.empty()&&realm.warning<tick-18*tickRate)order(id,Verb::Evacuate);
  }
  for(int id:actors){
    auto& u=objects[id];
    if(u.owner!=player||!u.alive())continue;
    ++total[int(u.kind)];
    if(!u.active())continue;
    if(u.kind==Worker){
      workers.push_back(id);
      if(u.order.task==Task::Build)builders.push_back(u.order.target);
      if(valid(u.source))assigned[int(yields(objects[u.source].kind))]++;
    }else if(military(u.kind))army.push_back(id);
    else if(u.kind==Trader && u.order.task==Task::Idle && site[int(Market)])
      order(id,Verb::Target,0,nearest(-1,u.p,Post));
  }
  auto builder=[&](Point p){
    float best=1e9f;int result=0;
    for(int id:workers){
      auto& u=objects[id];
      if(u.order.task==Task::Build)continue;
      float d=distance(u.p,p)+(u.load?8:0);
      if(d<best){best=d;result=id;}
    }
    return result;
  };
  for(int id:incomplete)
    if(std::ranges::find(builders,id)==builders.end()){
      if(int who=builder(objects[id].p)) order(who,Verb::Target,0,id);
    }
  auto need=[&](Kind k,int n=1){return total[int(k)]<n;};
  auto build=[&](Kind kind){
    if(!realm.canPay(spec(kind).cost)||workers.empty())return false;
    Point front=(Point{}-home).unit();
    for(int n=0;n<134;n++){
      float theta=n*2.399963f+int(kind)*.65f;
      float radius=7.f+n*.127f;
      Point p=home+front*(radius*steady::cos(theta))+right(front)*(radius*steady::sin(theta));
      if(kind==Tower && (dot(p-home,front)<7 || radius<11))continue;
      if(!canPlace(player,kind,p,true))continue;
      int who=builder(p);
      if(!who)return false;
      return order(who,Verb::Build,int(kind),0,p);
    }
    return false;
  };
  int spaceLeft=std::min(config.limit,realm.capacity)-realm.population-realm.reserved;
  if(incomplete.size()<3){
    if(spaceLeft<6 && realm.capacity<config.limit && total[int(House)]==done[int(House)])build(House);
    else if(need(Barracks))build(Barracks);
    else if(need(Range))build(Range);
    else if(need(Market))build(Market);
    else if(need(Tower,hard?2:1))build(Tower);
    else if(need(Depot))build(Depot);
    else if(need(Forge))build(Forge);
    else if(realm.has(Tech::Town) && need(Workshop))build(Workshop);
    else if(need(Farm,easy?2:3))build(Farm);
    else if(need(Barracks,2)&&!easy)build(Barracks);
  }
  // Maintain a balanced labour pool and send idle workers back out after a raid.
  const int target[]{8,6,2,4};
  for(int id:workers){
    auto& u=objects[id];
    if(!u.idleWorker() && u.order.task!=Task::Guard)continue;
    float best=1.e8f;
    int choice=0,category=0;
    for(Kind k:{Tree,Berries,Farm,Rock,Ore}){
      int node=deposit(player,k,home);
      if(!node)continue;
      int r=int(yields(k));
      float ratio=float(assigned[r])/target[r];
      float score=ratio*124+distance(objects[node].p,home)+std::min(17.f,wallet[r]*.021f);
      if(k==Farm)score-=3;
      if(score<best){best=score;choice=node;category=r;}
    }
    if(choice && order(id,Verb::Target,0,choice))++assigned[category];
  }
  for(int id:workers){
    auto& u=objects[id];
    if(u.order.task!=Task::Gather||!valid(u.source)||u.load)continue;
    int r=int(yields(objects[u.source].kind));
    if(assigned[r]>2 && wallet[r]>950 && wallet[0]<180 && r!=0){
      int farm=deposit(player,Farm,u.p);
      if(farm&&order(id,Verb::Target,0,farm))--assigned[r];
    }
  }
  auto train=[&](Kind b,Kind unit){
    int id=site[int(b)];
    if(id && objects[id].queue.empty() && order(id,Verb::Train,int(unit)))++total[int(unit)];
  };
  if(need(Worker,populationWanted))train(Town,Worker);
  int market=site[int(Market)];
  if(market){
    if(need(Trader,hard?4:2))train(Market,Trader);
    for(int i=0;i<3;i++){
      if(wallet[i]>610&&wallet[3]<245)order(market,Verb::Sell,i);
      if(wallet[i]<76&&wallet[3]>270)order(market,Verb::Buy,i);
    }
  }
  auto research=[&](Tech t){
    int id=site[int(tech(t).site)];
    if(id && objects[id].queue.empty() && !((realm.pending|realm.upgrades)&(1u<<int(t))))
       order(id,Verb::Research,int(t));
  };
  if(tick>tickRate*(hard?75:120) && army.size()>=7){
    research(Tech::Town);
    research(Tech::Harvest);research(Tech::Saw);
    if(realm.has(Tech::Town)){
      research(Tech::Armour);research(Tech::Blades);research(Tech::Fletching);
      research(Tech::Caravan);research(Tech::Masonry);
      if(need(Ram,3))train(Workshop,Ram);
    }
  }
  if(!easy || tick%(tickRate*3)<tickRate){
    int n=total[int(Guard)]+total[int(Spear)]+total[int(Champion)];
    if(realm.has(Tech::Town)&& n%4==2&&wallet[3]>70)train(Barracks,Champion);
    if(n%3==(seat.faction==Faction::Greek?2:0)||wallet[3]<18)train(Barracks,Spear);
    else train(Barracks,seat.faction==Faction::Greek?Spear:Guard);
    if(total[int(Bowman)]<n*(seat.faction==Faction::Medieval?.86f:.51f))train(Range,Bowman);
  }
  if(army.empty())return;
  if(tick-realm.warning<6*tickRate && distance(home,realm.alarm)<23 && realm.lastRaid+tickRate*5<tick){
    realm.lastRaid=tick;
    apply(player,{Verb::AttackMove,0,0,realm.alarm,army});
    return;
  }
  if(tick<realm.nextWave||army.size()<size_t(easy?8:hard?9:11))return;
  Point targetPos{};
  float d=1e9f;
  for(int i=0;i<players;i++)if(enemy(player,i) && valid(sides[i].base)){
    float dist=distance(sides[i].capital,home);
    if(dist<d){d=dist;targetPos=sides[i].capital;}
  }
  if(d==1e9f)return;
  ++realm.wave;
  realm.nextWave=tick+tickRate*(easy?151:hard?65:94);
  apply(player,{Verb::AttackMove,0,0,targetPos,army});
}
} // namespace battle::rts
