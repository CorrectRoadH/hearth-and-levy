#include "town_fixture.hpp"

using namespace town_test;

namespace {
Settings fourTowns(){
  auto s=config();
  for(auto& slot:s.slots)slot.seat=Seat::Human;
  return s;
}
std::string request(Community& host,int a,int b,Relations action,int rate){
  Command c{Verb::Relations,int(action),b};
  c.rate=rate;
  return host.request(a,c);
}
void agree(Community& host,int a,int b,bool yes=true){
  const auto result=request(host,a,b,Relations::FreeTrade,yes);
  check(result.empty(),result.c_str());
}
void travel(Community& host,int a,int b,Travel policy){
  const auto result=request(host,a,b,Relations::Travel,int(policy));
  check(result.empty(),result.c_str());
}
void privateView(const Community& host,const World& w,int player){
  World guest(w.config,[](World& x){x.managed=true;});
  TownView ledger;
  auto bytes=snapshot(w,host.view(player),player);
  wire::Reader reader(bytes.data);
  receiveView(reader,guest,ledger,player);
  for(int a=0;a<players;++a){
    check(ledger.borders[a].signedPact()==w.truce(player,a),"own trade agreements missing from ledger");
    for(int b=0;b<players;++b)
      check(guest.truce(a,b)==((player==a||player==b)&&w.truce(a,b)),"trade agreement leaked across seats");
  }
}
void reciprocal(){
  World w(fourTowns(),Community::found);
  Community host(w);
  check(!request(host,0,0,Relations::FreeTrade,1).empty(),"self pact accepted");
  agree(host,0,1);
  check(!w.truce(0,1)&&w.enemy(0,1)&&host.view(1).borders[0].invited,"unilateral peace");
  check(!request(host,0,1,Relations::Travel,int(Travel::Visit)).empty(),"unsigned visit accepted");
  agree(host,1,0);
  agree(host,2,3);
  agree(host,3,2);
  check(w.truce(0,1)&&w.truce(1,0)&&!w.enemy(0,1)&&!w.allied(0,1),"mutual truce");
  check(w.truce(2,3)&&w.enemy(0,3)&&w.enemy(2,1),"pact escaped pair");
  for(int player=0;player<players;++player)privateView(host,w,player);
  agree(host,0,1,false);
  check(w.enemy(0,1)&&w.enemy(1,0)&&w.truce(2,3),"withdrawal broke other pacts");
  for(int player=0;player<players;++player)privateView(host,w,player);
}

void marketTowns(World& w){
  w.managed=true;
  for(int i=0;i<players;++i){
    auto& side=w.sides[i];
    side.stock={180,160,80,100};
    const float forward=i%2?-1.f:1.f;
    const Point at=side.capital={-28*forward,i<2?0.f:78.f};
    side.base=w.spawn(Town,i,at);
    w.spawn(Market,i,at+Point{9*forward,0});
    for(int h=0;h<4;++h)w.spawn(House,i,at+Point{-7*forward,6.f*h-8});
    for(int n=0;n<6;++n)
      w.spawn(Worker,i,at+Point{(n?5.f:13.f)*forward,n?1.6f*n-5:0});
  }
}
void fullTowns(World& w){
  marketTowns(w);
  const Point centre=w.sides[1].capital;
  for(int i=6;i<w.config.limit-1;++i)
    w.spawn(Worker,1,centre+Point{2.f*(i%10),-13.f-1.8f*(i/10)});
  for(int h=4;h<w.config.limit/2+1;++h)
    w.spawn(House,1,centre+Point{14.f+6.f*(h%8),-9.f+6.f*(h/8)});
}

struct Route{
  static Settings settings(bool bot){
    auto s=fourTowns();
    s.map=Map::Frontier;
    s.limit=80;
    if(bot)s.slots[1].seat=Seat::Normal;
    return s;
  }
  World w;
  Community host;
  int id;
  Object& visitor;
  TownView& town(int player){return const_cast<TownView&>(host.view(player));}
  Resident& person(){return *town(0).find(id);}
  Family& household(){return town(0).families[person().family];}
  explicit Route(bool bot=false,World::Layout map=marketTowns):w(settings(bot),map),host(w),
    id(town(0).adults.front().id),visitor(w.objects[id]){
    w.tick=Community::day+6*tickRate;
    for(int i=0;i<players;++i){
      Command hold{Verb::Hold};
      for(auto& r:town(i).adults)hold.ids.push_back(r.id);
      check(host.request(i,hold).empty(),"isolate town workers");
      check(host.request(i,{Verb::TradePolicy,0}).empty(),"pause caravan imports");
    }
    agree(host,0,1);
    if(!bot)agree(host,1,0);
    step(4*tickRate);
    check(w.truce(0,1),"unanswered proposal");
  }
  void step(int count=1){
    const int before=coins(w,host);
    while(count--){
      if((w.tick+1)%tickRate==0)for(int i=0;i<players;++i){
        Command hold{Verb::Hold};
        for(const auto& r:town(i).adults){
          if(r.id!=id&&r.manualUntil==w.tick+1&&w.objects[r.id].order.task==Task::Guard)
            hold.ids.push_back(r.id);
        }
        if(!hold.ids.empty())check(host.request(i,hold).empty(),"renew bystander guard");
      }
      host.step();
      check(coins(w,host)==before,"border trade issued or lost money");
    }
  }
  void release(){
    check(host.request(0,{Verb::Release,0,0,{},{id}}).empty(),"release one worker");
    step(tickRate);
  }
  void depart(Travel a,Travel b){
    travel(host,0,1,a);
    if(!w.config.slots[1].bot())travel(host,1,0,b);
    release();
    check(person().trip.stage==Journey::Outward&&visitor.order.passage==1,"no outward journey");
    check(!w.visible(0,w.objects[person().trip.site]),"agreement gave town vision");
    privateView(host,w,0);
    for(int i=0;i<50*tickRate&&person().trip.stage==Journey::Outward;++i)step();
    check(person().trip.stage==Journey::Meeting&&w.visible(0,w.objects[person().trip.site]),
          "did not physically reach the market");
    step(person().trip.until-w.tick-1);
  }
  void returned(){
    check(person().trip.stage==Journey::Inward,"visitor did not turn home");
    for(int i=0;i<60*tickRate&&person().trip.active();++i)step();
    check(!person().trip.active()&&distance(visitor.p,w.sides[0].capital)<10.f&&
          visitor.order.passage<0&&person().outings==1,"return was not completed at home");
    privateView(host,w,0);
  }
};

void visits(){
  for(int open:{0,1}){
    Route r;
    travel(r.host,open,1-open,Travel::Settle);
    r.release();
    check(!r.person().trip.active(),"one-sided travel rights let a resident leave");
  }
  Route r;
  r.depart(Travel::Settle,Travel::Visit);
  auto& home=r.household();
  home.civic.trust=0;
  home.pantry=1;
  auto& counter=r.w.sides[1].stock;
  const int coins=home.coins,food=counter[0],gold=counter[3];
  const int price=r.town(1).market.price[Resource::Food];
  r.step();
  const auto& report=r.town(0).borders[1];
  check(report.visits==1&&report.meetings==1&&r.town(1).borders[0].meetings==1,"no personal meeting");
  check(!report.moved&&r.visitor.owner==0,"one-sided settlement");
  int bought=report.purchases;
  check(bought==4&&r.person().possessions[Resource::Food]==bought&&counter[0]==food-bought,
        "market did not transfer the resident's purchase");
  check(coins-home.coins==bought*price&&counter[3]-gold==bought*price,"foreign sale payment");
  r.returned();
}

void borderChanges(){
  for(bool withdraw:{false,true}){
    Route r;
    r.depart(Travel::Visit,Travel::Visit);
    const int local=r.town(1).adults.front().id;
    Command attack{Verb::FieldOrder,int(FieldOrder::Attack),r.id,{},{local}};
    check(r.w.visible(1,r.visitor)&&!r.host.request(1,attack).empty(),"partner could order an attack");
    if(withdraw)agree(r.host,1,0,false);
    else travel(r.host,1,0,Travel::Stay);
    r.step();
    check(!r.town(0).borders[1].visits&&r.w.safeConduct(1,r.visitor),
          "closed border traded or denied departing civilian passage");
    if(withdraw){
      check(r.host.request(1,attack).empty()&&r.w.objects[local].order.task==Task::Attack,
            "former partner could not target a visible traveller");
      check(r.host.request(1,{Verb::FieldOrder,int(FieldOrder::Halt),0,{},{local}}).empty(),
            "could not stand down");
    }else check(r.w.truce(0,1),"closing travel broke commercial agreement");
    r.returned();
  }
  Route r;
  r.depart(Travel::Settle,Travel::Settle);
  check(r.host.request(0,{Verb::FieldOrder,int(FieldOrder::Recall),0,{},{r.id}}).empty(),
        "player could not recall a traveller");
  r.step();
  check(!r.person().trip.active()&&!r.town(0).borders[1].visits&&r.visitor.order.passage<0,
        "recalled resident continued their cancelled visit");
}

void localSupply(){
  Route r;
  r.depart(Travel::Visit,Travel::Visit);
  // A private seller's food can appear in "offered", even when every
  // public meal is needed locally. Neither purse should be charged.
  auto& host=r.town(1);
  r.household().pantry=0;
  r.household().firewood=10;
  r.w.sides[1].stock[0]=7;
  host.market.goal[Resource::Food]=0;
  host.adults.front().possessions[Resource::Food]=20;
  for(auto& resident:host.adults){
    auto& local=r.w.objects[resident.id];
    local.p=local.prev=local.anchor=r.w.sides[1].capital+Point{8,5};
  }
  r.w.spawn(Ram,1,r.visitor.p+Point{0,3});
  r.step();
  const auto& report=r.town(0).borders[1];
  check(report.visits==1&&!report.meetings,"a siege engine counted as a local resident");
  check(!report.purchases&&r.w.sides[1].stock[0]==7&&host.adults.front().possessions[Resource::Food]==20,
        "visitor bought reserved or privately owned supplies");
}

void migration(){
  Route r;
  r.depart(Travel::Settle,Travel::Settle);
  auto& source=r.town(0);
  auto& host=r.town(1);
  auto& family=r.household();
  family.civic.trust=0;
  family.pantry=1;
  source.chest(family.house)->stock[Resource::Ore]=3;
  auto& person=r.person();
  person.pocket=2;
  person.possessions[Resource::Ore]=2;
  person.equipped.pieces.weapon=r.visitor.arms.weapon=Resource::Sword;
  person.skills.learn(Skill::Trade,12,r.w.config.skills);
  const Resident before=person;
  const int purse=family.coins,house=family.house,serial=host.textiles.nextItem;
  const int population=r.w.sides[1].population;
  const auto appearance=r.visitor.appearance;
  r.step();
  check(!source.find(r.id)&&host.find(r.id)&&r.visitor.owner==1&&r.visitor.appearance==appearance,
        "relocation did not transfer the original resident");
  const auto& now=*host.find(r.id);
  const auto& newHome=host.families[now.family];
  check(now.possessions==before.possessions&&now.pocket==before.pocket&&now.equipped==before.equipped&&
        now.skills==before.skills&&now.wayfarerUntil>r.w.tick&&!now.trip.active(),"migrant lost private effects");
  for(size_t i=0;i<now.clothes.size();++i){
    auto piece=before.clothes[i];
    piece.serial=serial+int(i);
    check(now.clothes[i]==piece,"clothes duplicated, changed or reused a local serial");
  }
  check(source.borders[1].moved==1&&host.borders[0].arrivals==1&&
        r.w.sides[1].population==population+1&&r.w.sides[0].population==5,"migration counts");
  check(family.coins==purse&&family.house==house&&source.chest(house)->stock[Resource::Ore]==3&&
        !source.borders[1].purchases,"migration spent the old family's food budget or took its chest");
  check(!newHome.pantry&&!newHome.firewood&&!newHome.coins&&newHome.house&&
        host.chest(newHome.house)->family==newHome.id,"relocation created supplies or failed to assign a house");
  check(!r.host.request(0,{Verb::Hold,0,0,{},{r.id}}).empty(),"former town retained control");
  for(int seat=0;seat<players;++seat)privateView(r.host,r.w,seat);
}

void households(){
  for(int reason=0;reason<4;++reason){
    Route r(false,reason==0?fullTowns:marketTowns);
    r.depart(Travel::Settle,Travel::Settle);
    auto& dest=r.town(1);
    r.household().civic.trust=0;
    if(reason==0){
      check(int(dest.adults.size())==r.w.config.limit-1&&dest.homes.back().family==0,"capacity precondition");
      dest.families.front().children.push_back({r.w.tick,{dest.adults[0].id,dest.adults[1].id}});
    }else if(reason==1){
      r.household().children.push_back({r.w.tick,{r.id,r.town(0).adults[1].id}});
    }else if(reason==2){
      r.w.sides[1].stock[0]=2;
    }else{
      r.w.objects[dest.homes.back().house].hp=0;
    }
    r.step();
    check(r.visitor.owner==0&&r.person().trip.stage==Journey::Inward&&!dest.borders[0].arrivals,
          "settled over population cap, leaving dependents or without shelter and meals");
    privateView(r.host,r.w,1);
  }
}

void diplomaticBot(){
  Route r(true);
  auto& bot=r.town(1);
  auto& policy=bot.borders[0].policy;
  check(policy==Travel::Settle,"prosperous bot did not offer settlement");
  auto& food=r.w.sides[1].stock[0];
  food=10;
  r.step(tickRate);
  check(policy==Travel::Visit,"scarce stock did not stop permanent arrivals");
  food=0;
  r.step(tickRate);
  check(policy==Travel::Stay,"famine did not suspend visits");
  food=100;
  bot.watch.contact=r.w.tick;
  r.step(tickRate);
  check(policy==Travel::Stay&&r.w.truce(0,1),"raid did not suspend visits while preserving trade");
  r.step(12*tickRate);
  check(policy==Travel::Settle,"bot borders did not reopen after the danger passed");
}
}
int main(){
  reciprocal();
  visits();
  borderChanges();
  localSupply();
  migration();
  households();
  diplomaticBot();
}
