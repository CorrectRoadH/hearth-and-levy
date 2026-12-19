#pragma once
#include "town/view.hpp"
#include <cstdio>
#include <cstdlib>

namespace town_test {
using namespace battle::rts;
using battle::Point;
using enum Kind;

inline void check(bool ok,const char* why){
  if(ok)return;
  std::fprintf(stderr,"Town check failed: %s\n",why);
  std::exit(1);
}
inline Settings config(){
  Settings s;
  s.slots[1].seat=Seat::Human;
  return s;
}
inline void village(World& w){
  w.managed=true;
  for(int i=2;i<players;i++)w.sides[i].defeated=0;
  for(int i=0;i<2;i++){
    auto& side=w.sides[i];
    side.stock={80,110,45,100};
    Point at=side.capital={i?29.f:-29.f,0};
    side.base=w.spawn(Town,i,at);
    w.spawn(House,i,at+Point{-7,0});
    w.spawn(House,i,at+Point{-7,6});
    w.spawn(Worker,i,at+Point{5,0});
    w.spawn(Worker,i,at+Point{5,2});
    w.spawn(Worker,i,at+Point{-4,-5});
    w.spawn(Worker,i,at+Point{0,5});
    w.spawn(Tree,-1,at+Point{8,0});
    w.spawn(Berries,-1,at+Point{8,5});
    w.spawn(Rock,-1,at+Point{11,-6});
    w.spawn(Ore,-1,at+Point{9,9});
  }
  w.spawn(Post,-1,{0,0});
}
// Physical purses plus wages and export receipts temporarily held in escrow.
inline int coins(const World& w,const Community& host){
  int value=host.exchange().stock[Resource::Gold];
  for(int i=0;i<players;i++){
    auto& t=host.view(i);
    value+=w.sides[i].stock[3]+t.heldCoins;
    for(auto& f:t.families)value+=f.coins+f.held+f.clothingHeld;
    for(auto& r:t.adults){
      value+=r.visit.payment+r.pocket;
      auto& u=w.objects[r.id];
      if(u.cargo==Resource::Gold)value+=u.load;
      auto& a=r.agreement;
      if(a.stage==Delivery::Export)value+=a.price*a.quota;
    }
  }
  return value;
}

struct Game {
  World w{config(),village};
  Community host{w};
  const TownView& t=host.view(0);
  Realm& side=w.sides[0];
  int id=t.adults.front().id;
  Object& u=w.objects[id];
  int purse=coins(w,host);
  Game(){
    for(int i=0;i<2;i++){
      Command hold{Verb::Hold};
      for(auto& r:host.view(i).adults)hold.ids.push_back(r.id);
      check(host.request(i,hold).empty(),"isolate worker");
      check(host.request(i,{Verb::TradePolicy,0}).empty(),"disable automatic dispatch");
    }
  }
  void send(Command c){
    auto result=host.request(0,c);
    if(!result.empty()){std::fprintf(stderr,"Order %d refused: %s\n",int(c.verb),result.c_str());std::exit(1);}
  }
  // A walk across the enlarged town can outlast one quarter-day
  // hold. In single-person transfer tests, renew existing hold orders
  // on bystanders. Releasing or employing a bystander still ends it.
  bool keepBystanders=false;
  void renewHolds(){
    if(!keepBystanders||(w.tick+1)%tickRate)return;
    for(int i=0;i<2;++i){
      Command hold{Verb::Hold};
      for(const auto& r:host.view(i).adults){
        const auto& actor=w.objects[r.id];
        if(r.id!=id&&r.manualUntil==w.tick+1&&actor.order.task==Task::Guard&&
           actor.kind==Worker&&actor.active()&&!r.visit.active()&&!r.agreement.active())
          hold.ids.push_back(r.id);
      }
      if(!hold.ids.empty())check(host.request(i,hold).empty(),"renew isolated worker orders");
    }
  }
  void step(int n=1){
    while(n--){
      renewHolds();
      host.step();
      check(coins(w,host)==purse,"coins created or destroyed");
      check(side.stock[3]>=0&&t.heldCoins>=0&&t.heldMeals>=0,"negative cash or reserve");
    }
  }
  template<class Test>void until(Test done,int seconds=25){
    for(int n=seconds*tickRate;n>0&&!done();--n)step();
    if(!done()){
      std::fprintf(stderr,"tick %d resident %d job %d task %d stage %d load %d position %.1f %.1f\n",
        w.tick,id,int(r().job),int(u.order.task),int(r().agreement.stage),u.load,u.p.x,u.p.z);
      check(false,"action did not complete");
    }
  }
  const Resident& r()const{return *t.find(id);}
  const Family& family()const{return t.families[r().family];}
  int spawn(Kind k,Point offset){return w.spawn(k,0,side.capital+offset);}
  void set(Job job){send({Verb::Assign,int(job),0,{},{id}});}
  void personal(Job job){send({Verb::TimeOff,int(job),0,{},{id}});}
  void stop(){send({Verb::Stop,0,0,{},{id}});}
  bool logged(Entry reason)const{
    return std::ranges::any_of(t.history,[&](const Statement& h){return h.reason==reason;});
  }
};
} // namespace town_test
