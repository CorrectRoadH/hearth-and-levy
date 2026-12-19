#include "council_fixture.hpp"

using namespace council_test;
namespace {
using enum WarStage;
Settings seats() {
  auto s=config();
  s.slots[2].seat=Seat::Human;
  s.fog=false;
  return s;
}
// A small watch, two neighbours. The closer depot belongs to the trade
// partner. No berries, seeded fields, emergency imports or free meals.
void layout(World& w) {
  w.managed=true;
  w.sides[3].defeated=0;
  for(int seat=0;seat<3;++seat){
    auto& side=w.sides[seat];
    Point p=side.capital=seat==0?Point{-33,0}:seat==1?Point{-10,43}:Point{37,0};
    side.stock={seat?210:0,180,150,seat?180:0};
    side.base=w.spawn(Town,seat,p);
    for(int n=-1;n<=1;++n)w.spawn(House,seat,p+Point{-10.f,7.f*n});
    if(seat)w.spawn(Worker,seat,p+Point{0,-6});
    else for(int n=0;n<6;++n)w.spawn(n<4?Guard:Bowman,seat,p+Point{5.f+1.6f*(n%3),n<3?-2.f:2.f});
  }
  w.spawn(Depot,1,{-22,25});
  w.spawn(Depot,2,{10,0});
}
struct Front {
  World w{seats(),layout};
  Community host{w};
  TownView& t=const_cast<TownView&>(host.view(0));
  const WarCouncil& c=t.war;
  int declaration=0;
  Front(WarOrder strategy) {
    for(int i=0;i<3;++i)check(host.request(i,{Verb::TradePolicy,0}).empty(),"suspend automatic imports");
    for(int i=0;i<2;++i){
      Command pact{Verb::Relations,int(Relations::FreeTrade),1-i};
      pact.rate=1;
      check(host.request(i,transmitted(pact)).empty(),"reciprocal free trade");
    }
    check(!w.enemy(0,1)&&w.enemy(0,2),"pact changed the wrong frontier");
    for(auto &f:t.families)f.coins=f.pantry=0;
    for(auto &box:t.homes)box.stock[Resource::Food]=0;
    for(auto &r:t.adults){
      r.possessions[Resource::Food]=0;
      r.choice=r.job=w.objects[r.id].kind==Guard?Job::Watch:Job::Archer;
      r.nextPay=Community::day/4;
    }
    t.granary={};
    check(host.request(0,transmitted({Verb::War,int(strategy)})).empty(),"set war powers");
  }
  void step(int seconds=1) {
    for(int i=0;i<seconds*tickRate;++i) {
      host.step();
      check(w.sides[0].stock[3]>=0&&w.sides[0].stock[0]>=0,"overdrawn stores");
      check(!host.view(1).war.incoming[0].tick&&w.truce(0,1),"raided a treaty partner");
      if(!declaration&&c.declarations)declaration=w.tick;
    }
  }
  void awaitStage(WarStage stage,int seconds) {
    while(c.stage!=stage&&seconds-->0)step();
    if(c.stage!=stage)
      std::fprintf(stderr,"day %.2f stage %d block %d support %d hungry %d funds %d ready %d away %d delivery %d\n",
        float(w.tick)/Community::day,int(c.stage),int(c.block),c.demand[0].support,t.hungryHomes(),
        w.sides[0].stock[3],c.ready,c.away,c.delivered);
    check(c.stage==stage,"expected food conflict phase");
  }
  int arrears() const {
    int total=0;
    for(auto& r:t.adults)total+=r.marchOwed;
    return total;
  }
  void mirror() const {
    for(int p=0;p<3;++p) {
      World copy(w.config,[](World& x){x.managed=true;});
      auto data=snapshot(w,host.view(p),p);
      TownView v;
      wire::Reader in(data.data);
      receiveView(in,copy,v,p);
      auto& source=host.view(p);
      check(v.war==source.war&&v.families==source.families&&v.adults==source.adults&&
            v.borders==source.borders,"conflict or pact changed in a guest snapshot");
      check(copy.truce(0,1)==(p<2)&&copy.enemy(0,2),"treaty leaked or diverged");
      if(p)check(!v.war.declarations&&!copy.sides[0].stock[3]&&!v.find(t.adults.front().id),
                 "foreign credit, roster or private council leaked");
    }
  }
};
void credit() {
  Front g(WarOrder::Delegate);
  g.awaitStage(Muster,125);
  check(g.c.reason==Resource::Food&&g.c.rival==2&&g.t.famine()&&g.c.sent==g.c.minimum&&
        g.c.ready>=g.c.reserve&&g.arrears()==g.c.sent*WarCouncil::marchPay,
        "unfunded sortie bypassed meals, consent, minimum size or debt");
  check(g.declaration>=Community::day/2,"a single late meal triggered a credit raid");
  check(g.host.view(2).war.incoming[0].tick==g.declaration,"rival did not receive the declaration");
  g.mirror();
  int cost=g.arrears();
  g.awaitStage(March,14);
  int stores=g.w.sides[2].stock[0];
  g.awaitStage(Return,70);
  check(g.c.carried>0&&!g.w.sides[0].stock[0]&&stores-g.w.sides[2].stock[0]>=g.c.carried,
        "food appeared before carriers came home");
  int returning=g.c.carried;
  g.awaitStage(Recover,75);
  check(g.c.delivered==returning&&g.c.outcome==WarOutcome::Captured&&g.arrears()==cost,
        "delivered goods lost or march credit forgotten");
  int purse=coins(g.w,g.host);
  g.w.sides[0].stock[3]+=cost;
  g.step();
  check(!g.arrears()&&coins(g.w,g.host)==purse+cost,"repayment created money");
  std::printf("Food war at %.1fs. Pact protected, %d sent, %d meals returned, %d march coins repaid.\n",
              g.declaration*tickSeconds,g.c.sent,g.c.delivered,cost);
}
// After the harvest fails, these workers have no watch, no gear on
// the public rack and no employer who can pay them. Start with ordinary
// household cupboards. No hunger, vote, job, route or target is scripted.
void famineVillage(World& w){
  w.managed=true;
  for(int i=2;i<players;++i)w.sides[i].defeated=0;
  for(int i=0;i<2;++i){
    auto& side=w.sides[i];
    const Point at=side.capital={i?42.f:-42.f,0.f};
    side.base=w.spawn(Town,i,at);
    side.stock=i?Stock{270,0,0,15}:Stock{};
    for(int n=0;n<4;++n)w.spawn(House,i,at+Point{-9.f,(float(n)-1.5f)*6.f});
    for(int n=0;n<8;++n)w.spawn(Worker,i,at+Point{5.f+1.5f*(n%2),-3.5f+float(n/2)*2.f});
  }
  w.spawn(Depot,1,{20,0});
}
void householdLevy(){
  auto setup=config();
  setup.fog=false;
  World w(setup,famineVillage);
  Community host(w);
  auto& t=const_cast<TownView&>(host.view(0));
  foundingArms(w,t);
  for(int i=0;i<2;++i)check(host.request(i,{Verb::TradePolicy,0}).empty(),"suspend imports");
  check(host.request(0,transmitted({Verb::War,int(WarOrder::Delegate)})).empty(),"war mandate");
  int bow=0,sword=0;
  for(auto& r:t.adults){
    if(r.possessions[Resource::Bow])bow=r.id;
    if(r.possessions[Resource::Sword])sword=r.id;
  }
  check(bow&&sword&&t.find(bow)->family!=t.find(sword)->family,"founders need distinct households");
  bool mobilised=false,received=false;
  int firstMiss=-1,petition=-1;
  for(int i=0;i<8*Community::day;++i){
    host.step();
    if(firstMiss<0&&t.hungryHomes()*2>int(t.families.size()))firstMiss=w.tick;
    if(t.war.reason==Resource::Food&&t.war.stage==Petition&&petition<0)petition=w.tick;
    if(w.tick%tickRate)continue;
    if(t.war.declared()&&!mobilised){
      check(firstMiss>=0&&t.war.reason==Resource::Food&&t.war.sent==2&&t.war.away==2,
            "untrained militia left without a famine");
      for(int id:{bow,sword}){
        auto& u=w.objects[id];auto& r=*t.find(id);
        check(r.post.duty==Duty::Expedition&&u.kind==Worker&&u.levy&&r.equipped.ownsWeapon()&&
              u.arms.weapon==(id==bow?Resource::Bow:Resource::Sword)&&!t.armoury[u.arms.weapon],
              "an untrained volunteer brought a public or invented weapon");
      }
      mobilised=true;
    }
    if(mobilised){
      auto message=snapshot(w,t,0);
      World copy(setup,[](World& other){other.managed=true;});
      TownView view;
      wire::Reader packet(message.data);
      receiveView(packet,copy,view,0);
      check(view.adults==t.adults&&view.war==t.war,"private militia snapshot changed");
    }
    if(t.war.stage==Recover&&t.war.delivered){
      check(t.find(sword)->possessions[Resource::Sword]==1&&t.find(bow)->possessions[Resource::Bow]==1&&
            !w.objects[sword].levy&&!w.objects[bow].levy,"a volunteer did not return to work with their arm");
      received=true;
      break;
    }
  }
  std::printf("Household famine, tick %d. Hungry %d/%zu at %d. Petition at %d. Stage %d, block %d, pressure %d, delivered %d.\n",
              w.tick,t.hungryHomes(),t.families.size(),firstMiss,petition,int(t.war.stage),int(t.war.block),t.war.demand[0].pressure,t.war.delivered);
  check(mobilised&&received,"starving families failed to bring back food with their own weapons");
}
void peace() {
  Front g(WarOrder::Consult);
  g.awaitStage(Petition,95);
  g.step(30);
  check(g.c.block==WarBlock::Consent&&!g.c.declarations,"council ignored player consent");
  int serial=g.c.serial;
  g.w.sides[0].stock[0]+=64;
  g.step(20);
  Command approve{Verb::War,int(WarOrder::Approve)};
  approve.serial=serial;
  check(!g.host.request(0,transmitted(approve)).empty(),"an old signature authorised a raid after relief");
  check(!g.c.demand[warIndex(Resource::Food)].shortage()&&g.c.reason!=Resource::Food&&
        !g.c.declarations&&!g.arrears(),"food petition remained after the shortage ended");
  Front defence(WarOrder::Defend);
  defence.step(120);
  check(!defence.c.declarations&&!defence.arrears()&&defence.c.block==WarBlock::DefenceOnly,
        "hunger overrode defence only");
}
}
int main() {
  credit();
  peace();
  householdLevy();
}
