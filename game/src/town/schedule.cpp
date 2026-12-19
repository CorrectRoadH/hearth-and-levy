#include "community.hpp"

namespace battle::rts {
using enum Kind;
namespace {
bool wants(const TownView& t,Job j){
  return t.bonus[int(j)]||std::ranges::any_of(t.adults,[j](const Resident& r){return r.choice==j;});
}
bool alarm(const TownView& t){
  return std::ranges::any_of(t.families,[](const Family& f){return f.memory>25;});
}
}
Kind Community::nextProject(int player,const TownView& t)const{
  if(!t.plans.empty())return t.plans.front().kind;
  auto has=[&](Kind kind){return w.count(player,kind,false)>0;};
  // A border raid can keep a single outbuilding under constant fire.
  // Open a training yard first so the town can put imported kits to use.
  if(alarm(t)&&has(Market)&&!has(Barracks))return Barracks;
  if(w.count(player,House,false)+w.count(player,Hall,false)+w.count(player,Manor,false)<int(t.families.size()))return House;
  if(!has(Market))return Market;
  int mouths=int(t.adults.size());
  for(auto& f:t.families)mouths+=int(f.children.size());
  // A planted field takes a full growing season before its first yield.
  // Plan the next one ahead of population growth rather than waiting for famine.
  const int farms=w.count(player,Farm,false);
  // A household eats four times a day. Mature towns need enough land to
  // cover cooks' recipes, planting seed, and time spent hauling the harvest.
  int fields=std::max(1,(mouths+13)/14);
  if(mouths>24&&w.sides[player].stock[0]<mouths*2)
    fields=std::max(fields,(mouths+8)/9);
  if(farms<fields)return Farm;
  if(w.count(player,Market,false)<std::max(1,(mouths+25)/26))return Market;
  bool bows=t.watch.archers||alarm(t)||wants(t,Job::Archer);
  bool defense=t.watch.guards||alarm(t)||wants(t,Job::Watch)||bows||w.config.slots[player].bot();
  if(!has(Depot)&&(defense||t.market.office.atHome(TradePolicy::Defence)||wants(t,Job::Ore)||wants(t,Job::Smith)||
      t.market.goal[Resource::Ore]>16||t.market.goal[Resource::Kit]>2))return Depot;
  if(has(Depot)&&!has(Forge))return Forge;
  if(has(Forge)&&bows&&!has(Range))return Range;
  if(has(Forge)&&!has(Barracks))return Barracks;
  bool interest=wants(t,Job::Shepherd)||wants(t,Job::Weave)||wants(t,Job::Tan)||wants(t,Job::Tailor)||
      t.market.goal[Resource::Wool]||t.market.goal[Resource::Cloth]||
      std::ranges::any_of(t.adults,[](auto& r){return r.preferenceOrder.active();});
  if(interest||(w.tick>=day&&std::ranges::any_of(t.textiles.demand,[](int n){return n>0;}))){
    if(!has(Pasture))return Pasture;
    if(!has(Weaver))return Weaver;
    if(!has(Tannery)&&(wants(t,Job::Tan)||t.textiles.materials[Resource::Leather]))return Tannery;
    if(!has(Tailor))return Tailor;
  }
  return Count;
}
int Community::plannedSite(int player,TownView& t,Kind demand){
  bool afraid=alarm(t);
  bool danger=t.watch.alert(w.tick);
  auto& side=w.sides[player];
  bool urgent=afraid&&(demand==Barracks||demand==Range||demand==Forge||demand==Depot);
  int best=0,site=0;
  for(int id:w.structures){
    auto& b=w.objects[id];
    if(b.owner!=player||!b.alive())continue;
    bool repair=b.complete();
    if(repair&&(b.hp>=b.maxHp||!side.stock[b.kind==Wall?2:1]))continue;
    if(repair&&b.kind!=Town&&urgent)continue;
    if(repair&&b.kind!=Town&&afraid&&w.tick-side.warning<tickRate*10&&distance(b.p,side.alarm)<5)continue;
    int rank=repair?(b.kind==Town?52:12):b.kind==Town?100:
      afraid&&(b.kind==Tower||b.kind==Barracks)?60:residence(b.kind)?40:
      b.kind==Depot?24+5*t.bonus[int(Job::Ore)]:25;
    if(rank>best){best=rank;site=id;}
  }
  if(site||demand==Count||!side.canPay(spec(demand).cost))return site;
  if(!t.plans.empty()){
    auto& plan=t.plans.front();
    int id=demand==Wall?wallSection(player,plan,0):project(player,demand,plan.site);
    if(id){
      if(plan.sections>1){plan.site=plan.at(1);--plan.sections;}
      else t.plans.erase(t.plans.begin());
    }
    return id;
  }
  if((w.tick/tickRate)%4)return 0;
  Point centre=side.capital;
  if(demand==Depot){
    int ore=w.deposit(player,Ore,centre);
    if(!ore)return 0;
    centre=w.objects[ore].p;
  }
  // Once the first ring fills, search the visible outskirts as well.
  // Rotate the samples each cycle so a narrow site between roads can be used.
  for(int n=0;n<512&&!site;n++){
    float a=n*2.399963f+(n<128?0.f:float((w.tick/(tickRate*4))%31)*.137f);
    float radius=demand==Depot?5.1f+.0074f*n:n<128?8.2f+.082f*n:10.f+.047f*n;
    auto where=centre+Point{std::sin(a),std::cos(a)}*radius;
    if(danger&&demand!=Depot){
      // Give builders space behind the town. The damaged building marks
      // where a shot landed, not necessarily where the attackers are.
      if(distance(where,t.watch.lastSeen)<18.f+spec(demand).radius)continue;
      if(n<384&&dot(where-centre,t.watch.lastSeen-centre)>0)continue;
    }
    if(w.canPlace(player,demand,where,n<384))site=project(player,demand,where);
  }
  return site;
}

void Community::schedule(int player,TownView& t){
  auto& side=w.sides[player];
  const int second=w.tick/tickRate;
  const int camp=side.base;
  const bool settled=w.valid(camp)&&w.objects[camp].complete();
  auto site=[&](Kind k){return w.nearest(player,side.capital,k);};
  int pasture=0;
  for(auto& animal:w.sheep)if(animal.owner==player&&w.valid(animal.pen)&&animal.fleece==100&&!animal.shearer&&
        distance(animal.p,w.objects[animal.pen].p)<w.objects[animal.pen].radius()){
    pasture=animal.pen;break;
  }
  const int loom=site(Weaver),tannery=site(Tannery),tailor=site(Tailor);
  const int market=site(Market),forge=site(Forge),barracks=site(Barracks),range=site(Range);
  int mine=site(Depot),seam=mine?w.deposit(player,Ore,w.objects[mine].p):0;
  if(seam&&distance(w.objects[seam].p,w.objects[mine].p)>9)seam=0;
  const int mouths=std::max(side.population,int(t.adults.size()));
  const int kitchens=std::clamp((mouths+12)/13,2,7);
  std::vector<int> ripe;
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner==player&&b.kind==Farm&&b.alive()&&b.amount>0&&b.complete())
      ripe.push_back(id);
  }
  int food=w.deposit(player,Berries,side.capital);
  int field=0;
  auto emptyPlot=[&]{
    for(int id:w.structures){
      auto& b=w.objects[id];
      if(b.owner==player&&b.kind==Farm&&b.alive()&&b.complete()&&seedFor(t,b.field)!=Resource::Count)return id;
    }
    return 0;
  };
  field=emptyPlot();
  const int timber=w.deposit(player,Tree,side.capital),stone=w.deposit(player,Rock,side.capital);
  const Kind priority=nextProject(player,t);
  const int projectId=plannedSite(player,t,priority);
  if(projectId)prices(player,t,nextProject(player,t));
  const bool afraid=alarm(t),bot=w.config.slots[player].bot();
  const auto strength=t.watchReport(w,player);
  const int guards=strength.guards.serving,archers=strength.archers.serving;
  const int recruits=strength.guards.target,bowmen=strength.archers.target;
  const auto& m=t.market;
  std::array<int,int(Job::Count)> assigned{};
  for(auto& r:t.adults)if(r.agreement.publicWork())++assigned[int(r.job)];
  for(auto& r:t.adults){
    Object& u=w.objects[r.id];
    auto& family=t.families[r.family];
    if(u.controlled()||r.post.duty==Duty::Shelter||r.manualUntil>w.tick||(!r.agreement.active()&&r.visit.active()))continue;
    if(r.manualUntil&&r.post.duty==Duty::Field&&
       (u.inside||u.order.task!=Task::Idle||u.enemy))continue;
    if(r.manualUntil){
      r.post={};
      r.manualUntil=0;
      if(!r.agreement.active()){leave(u);w.issue(u,{});}
    }
    bool free=r.freeUntil>w.tick;
    if(!free){r.preference=Job::Auto;r.freeUntil=0;}
    if(military(u.kind)){
      if(!u.enemy&&!t.watch.alert(w.tick)&&r.choice==Job::Auto&&
         r.unpaidSince&&w.tick-r.unpaidSince>=day){
        demobilise(r,u);
        continue;
      }
      if(!u.enemy&&!t.watch.alert(w.tick)&&r.choice==Job::Auto&&w.tick%day==0&&
         w.tick-r.since>=day&&w.count(player,u.kind)>(u.kind==Bowman?bowmen:recruits)){
        demobilise(r,u);
        continue;
      }
      if(bot&&second>=165&&r.post.duty!=Duty::Respond&&
         (u.order.task==Task::Idle||u.order.task==Task::Patrol)&&!u.enemy){
        Point goal={-side.capital.x,-side.capital.z};
        for(auto& rival:w.sides)if(w.valid(rival.base)&&w.enemy(player,w.objects[rival.base].owner)&&
             w.sight[player].at(rival.capital)){goal=rival.capital;break;}
        w.issue(u,{Task::AttackMove,0,goal});
        r.post={Duty::Field};r.manualUntil=w.tick+day/4;
      }
      continue;
    }
    int hourNow=hour(w.tick+int(hash(r.id)%7)*tickRate);
    bool night=(hourNow>=21||hourNow<6)&&family.house&&!free;
    auto& a=r.agreement;
    if(a.active()){
      if(a.stage==Delivery::Returning){
        if(u.inside&&r.deliverySince>=0)continue;
        if(u.inside)leave(u);
        if(u.order.task!=Task::Deposit||!w.valid(u.order.target))returnLoad(r,u);
        continue;
      }
      if(r.job==Job::Explore){
        if(!night&&!afraid&&u.order.task==Task::Move&&w.tick<a.due)continue;
        bool arrived=u.order.task==Task::Idle;
        if(arrived)t.log(w.tick,r,Entry::Scouted,Resource::Food,0);
        settle(r,u,arrived);
        if(!night&&!afraid&&outing(r,u,false))continue;
      }else{
        bool working=u.inside?u.inside==r.workplace:
          (u.order.target==r.workplace&&u.order.task!=Task::Idle);
        if(working&&w.valid(r.workplace)&&w.tick<a.due&&(!night||r.job==Job::Trade))continue;
        if(a.publicWork())--assigned[int(r.job)];
        if(u.inside&&u.load)leave(u);
        cancel(r,u);
        if(a.active())continue;
      }
    }
    if(r.visit.active())continue;
    if(night){
      if(u.inside!=family.house){
        leave(u);
        if(u.order.task!=Task::Garrison||u.order.target!=family.house)
          w.issue(u,{Task::Garrison,family.house,w.objects[family.house].p});
      }
      continue;
    }
    if(u.inside)leave(u);
    if(u.enemy)continue;
    // An appointed trader has first call on funded trips. Between orders
    // they still work, eat, rest and shop under the ordinary household rules.
    const bool officer=m.office.resident==r.id;
    if(officer&&market&&!free&&!assigned[int(Job::Trade)]&&shipment(player,t).quantity&&
       accept(r,u,Job::Trade,market)){
      ++assigned[int(Job::Trade)];
      continue;
    }
    // Stagger leisure. Families that have recently lived through a raid
    // favour a short forage near home and a turn on the watch.
    int shift=((w.tick%day)*8/day+hash(r.id)%4)%4;
    bool opening=(t.armour||r.possessions[Resource::Kit])&&jobAllowed(Job::Watch,w.personSeed(r.id))&&
        ((barracks&&guards<t.watch.guards)||(range&&archers<t.watch.archers));
    bool leisure=r.choice==Job::Auto&&settled&&family.house&&!afraid&&!opening&&shift==0&&
                 w.tick-r.lastOuting>=tickRate*10;
    bool hungry=family.hunger&&family.pantry<2&&family.coins<t.foodPrice*2;
    if(free||leisure||(hungry&&r.choice==Job::Auto)){
      if(!hungry&&r.preference==Job::Auto&&commission(r,u))continue;
      if(outing(r,u,true)||free)continue;
    }
    Job job=Job::Auto;
    int target=0,score=-10000;
    auto bid=[&](Job j,int workplace,int value,int limit){
      if(!jobAllowed(j,w.personSeed(r.id))||!w.valid(workplace)||(r.choice!=Job::Auto&&r.choice!=j))return;
      int count=assigned[int(j)];
      if(count>=limit&&r.choice==Job::Auto)return;
      int weight=value+int(hash(r.id*41+int(j))%10)+7*t.bonus[int(j)]+4*r.skills.level(j)-count*7;
      if(weight>score){score=weight;target=workplace;job=j;}
    };
    bool emergency=projectId&&afraid&&w.objects[projectId].kind==Barracks&&!w.objects[projectId].complete();
    bid(Job::Build,projectId,projectId==camp?156:emergency?134:72,projectId==camp?8:3);
    if(settled){
      auto gatherBid=[&](Job j,int source,Resource good,int weight,int max){
        int demand=m.wanted[good];
        if(!demand&&!t.bonus[int(j)]&&r.choice!=j)return;
        if(!demand&&r.choice==Job::Auto&&t.balance(side,good)>2*m.goal[good]+50)return;
        if(demand<=14*(assigned[int(j)])&&!t.bonus[int(j)]&&r.choice!=j&&demand<20)return;
        bool shortfall=!projectId&&priority!=Count&&good<=Resource::Stone&&
            side.stock[int(good)]<spec(priority).cost[int(good)];
        if(shortfall)weight+=26;
        bid(j,source,weight+std::min(28,demand/2)+m.price[good]*2,max);
      };
      if(field)bid(Job::Sow,field,87,3);
      if(side.stock[1]&&cookFrom(t)!=Resource::Count&&(m.wanted[Resource::Food]||r.choice==Job::Cook||side.stock[0]<72))
        bid(Job::Cook,camp,family.hunger?116:side.stock[0]<mouths?105:92,kitchens);
      if(!ripe.empty()){
        int harvesters=std::min(8,2*int(ripe.size()));
        int id=ripe[assigned[int(Job::Food)]%ripe.size()];
        bid(Job::Food,id,side.stock[0]<mouths?106:84,harvesters);
      }
      gatherBid(Job::Food,food,Resource::Food,family.hunger?90:56,3);
      gatherBid(Job::Timber,timber,Resource::Wood,55,4);
      gatherBid(Job::Stone,stone,Resource::Stone,42,2);
      gatherBid(Job::Ore,seam,Resource::Ore,45,2);
      if(side.ore>=4&&side.stock[1]>=2&&(m.wanted[Resource::Kit]||r.choice==Job::Smith))
        bid(Job::Smith,forge,76,1);
      if(!officer&&(t.armour||r.possessions[Resource::Kit])){
        if(guards<recruits||r.choice==Job::Watch)bid(Job::Watch,barracks,(guards<t.watch.guards?118:86)+family.memory/4,1);
        if(side.stock[1]>=6&&(archers<bowmen||r.choice==Job::Archer))
          bid(Job::Archer,range,(archers<t.watch.archers?116:84)+family.memory/4,1);
      }
      auto& shop=t.textiles;
      bool tailorable=false;
      if(tailor&&market)for(auto& buyer:t.adults){
        if(!buyer.want.active()||buyer.fitting||buyer.visit.active()||buyer.budget<priceOf(t,buyer.want))continue;
        auto costs=recipe(buyer.want);
        if(std::ranges::all_of(goods,[&](auto g){return costs[g]<=t.balance(side,g);})){tailorable=true;break;}
      }
      if(tailorable)bid(Job::Tailor,tailor,82,2);
      if(shop.stock[Resource::Hide]&&side.stock[1]&&(m.wanted[Resource::Leather]||r.choice==Job::Tan))
        bid(Job::Tan,tannery,61,1);
      if((m.wanted[Resource::Cloth]&&shop.stock[Resource::Wool]>=3)||
         (m.wanted[Resource::Dye]&&side.stock[0]>int(t.adults.size())*2&&side.stock[1]))
        bid(Job::Weave,loom,66,1);
      if(m.wanted[Resource::Wool]||r.choice==Job::Shepherd||t.bonus[int(Job::Shepherd)])
        bid(Job::Shepherd,pasture,64,2);
      if(market&&!m.office.resident&&shipment(player,t).quantity)bid(Job::Trade,market,m.request.quantity?98:afraid&&!t.armour?107:53,1);
    }
    if(target&&accept(r,u,job,target)){++assigned[int(job)];if(job==Job::Sow)field=emptyPlot();continue;}
    if(r.choice==Job::Auto&&settled&&w.tick-r.lastOuting>tickRate*5&&
       (commission(r,u)||outing(r,u,true)))continue;
    if(u.order.task!=Task::Idle)w.issue(u,{});
  }
}
} // namespace battle::rts
