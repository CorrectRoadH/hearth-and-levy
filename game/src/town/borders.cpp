#include "community.hpp"

namespace battle::rts {
namespace {
bool permitted(const Border& outward,const Border& inward){
  return outward.signedPact()&&inward.signedPact()&&
         outward.policy!=Travel::Stay&&inward.policy!=Travel::Stay;
}
bool conflict(const TownView& t,int other){
  auto& war=t.war;
  return war.incoming[other].tick||((war.active()||war.stage==WarStage::Collect)&&war.rival==other);
}
int mouths(const TownView& t){
  int count=int(t.adults.size());
  for(const auto& family:t.families)count+=int(family.children.size());
  return count;
}
// A house with no registered tenant is only a vacancy once existing
// households have a roof. Casualties are reconciled after borders().
int vacancy(const World& w,int player,const TownView& t){
  const auto& side=w.sides[player];
  const int people=mouths(t);
  const int used=people+std::max(0,side.population-int(t.adults.size()))+side.reserved;
  if(used>=w.config.limit||side.stock[0]<people+1||t.hungryHomes()||
     std::ranges::any_of(t.families,[&](const Family& f){return !w.valid(f.house);}))return 0;
  for(const auto& chest:t.homes){
    if(chest.family||!w.valid(chest.house))continue;
    const auto& house=w.objects[chest.house];
    if(house.owner==player&&residence(house.kind)&&house.complete())return chest.house;
  }
  return 0;
}
Travel botPolicy(const World& w,int player,const TownView& t){
  const auto& stock=w.sides[player].stock;
  if(t.watch.alert(w.tick)||t.war.mobilising()||t.hungryHomes()||!stock[0])return Travel::Stay;
  const int settlers=mouths(t)+1;
  if(t.market.open&&stock[0]>=4*settlers&&stock[1]>=settlers&&stock[3]>=t.market.goal[Resource::Gold]&&
     vacancy(w,player,t))return Travel::Settle;
  return Travel::Visit;
}
bool privateTime(const TownView& t,const Resident& r,const Object& u){
  return u.active()&&u.kind==Kind::Worker&&!u.load&&!u.controlled()&&!u.enemy&&!u.recon&&
    r.choice==Job::Auto&&!r.directed&&!r.equipping&&!r.freeUntil&&!r.fitting&&!u.levy&&
    !r.equipped.borrowed&&!r.debt&&!r.marchOwed&&r.post.duty==Duty::None&&!r.visit.active()&&
    !r.agreement.active()&&r.id!=t.leader.resident&&r.id!=t.market.office.resident&&
    r.id!=t.errand.resident&&t.families[r.family].policy.trade!=Shopping::Closed;
}
bool mayLeave(const World& w,const TownView& t,const Resident& r){
  const auto& family=t.families[r.family];
  if(t.adults.size()<=4||r.offences||!family.children.empty()||
     (family.house&&!family.civic.unhappy()&&family.hunger<2))return false;
  bool housemate=false;
  int living=0;
  for(const auto& other:t.adults)if(w.valid(other.id)){
    ++living;
    if(other.id!=r.id&&other.family==r.family)housemate=true;
  }
  return living>4&&housemate;
}
int newHome(const World& w,const TownView& t,const TownView& host,const Resident& r,int player){
  const int other=r.trip.partner;
  if(t.borders[other].policy!=Travel::Settle||host.borders[player].policy!=Travel::Settle||
     !mayLeave(w,t,r))return 0;
  return vacancy(w,other,host);
}
}

void Community::pact(int player,int other,bool yes){
  auto& home=towns[player].borders[other];
  auto& guest=towns[other].borders[player];
  const bool active=home.signedPact();
  home.proposed=guest.invited=yes;
  if(!yes)home.invited=guest.proposed=false;
  const bool signedPact=home.signedPact();
  for(auto [a,b]:{std::pair{player,other},std::pair{other,player}}){
    auto& entry=towns[a].borders[b];
    if(signedPact){
      w.tradePacts[a]|=uint8_t(1u<<b);
      entry.until=w.tick+tickRate*4;
      if(w.config.slots[a].delegated())entry.policy=botPolicy(w,a,towns[a]);
    }else{
      w.tradePacts[a]&=uint8_t(~(1u<<b));
      entry.policy=Travel::Stay;
      if(!yes)entry.until=w.tick+day;
    }
    if(active!=signedPact){
      w.notify(a,std::string(signedPact?"Free trade agreed with ":"Trade pact ended with ")+
                 w.config.slots[b].name+".",w.sides[a].capital);
    }
  }
  if(yes&&!signedPact)w.notify(other,w.config.slots[player].name+" proposed free trade.",w.sides[other].capital);
  listings();
}
std::string Community::relations(int player,const Command& c){
  const int other=c.target;
  if(other==player||other>=players||!c.ids.empty()||c.value>=int(Relations::Count)||
     !w.config.slots[other].active()||w.sides[other].defeated>=0||c.rate<0)
    return "Choose another active town.";
  auto& t=towns[player];
  auto& entry=t.borders[other];
  if(Relations(c.value)==Relations::FreeTrade){
    if(c.rate>1)return "Propose or withdraw a trade agreement.";
    if(c.rate){
      if(entry.proposed)return "The proposal is already open.";
      if(conflict(t,other)||conflict(towns[other],player))return "Resolve the current conflict first.";
    }else if(!entry.proposed&&!entry.invited)return "No trade agreement to cancel.";
    pact(player,other,c.rate!=0);
  }else{
    if(c.rate>=int(Travel::Count)||!entry.signedPact())return "Sign a trade agreement first.";
    entry.policy=Travel(c.rate);
  }
  return {};
}

void Community::foreignMarket(int player,Resident& r,Object& u){
  const int other=r.trip.partner;
  auto& t=towns[player];auto& foreign=towns[other];
  auto& report=t.borders[other];
  auto& side=w.sides[other];
  auto& family=t.families[r.family];
  ++report.visits;
  bool met=false;
  // A social call needs a real person nearby. The counter can still trade
  // with a traveller when nobody is out in the square.
  w.space.around(u.p,8.f,[&](int id){
    auto& local=w.objects[id];
    if(!met&&local.active()&&local.owner==other&&local.kind!=Kind::Ram&&
       distance(local.p,u.p)<8.f&&foreign.find(id)&&!w.wallCover(u.p,local.p)){
      met=true;
      ++report.meetings;
      ++foreign.borders[player].meetings;
    }
  });
  if(met)t.log(w.tick,r,Entry::Met,Resource::Gold,0);
  if(w.objects[r.trip.site].kind!=Kind::Market)return;
  // Only public surplus is for sale. Buy a useful item at the counter's
  // current price rather than reserving hidden stock before departure.
  Inventory publicSale;
  prices(other,foreign,nextProject(other,foreign),&publicSale);
  const auto supplies=t.provisions(w)[r.family];
  // A departing resident may spend personal funds. A family purchase
  // belongs to the original household and must be carried back there.
  const bool relocating=newHome(w,t,foreign,r,player)!=0;
  const int budget=relocating?0:std::max(0,family.coins-family.policy.savings);
  Resource choice=Resource::Count;
  int best=0,cost=0,quantity=0;
  for(auto g:goods){
    int price=foreign.market.price[g];
    int available=publicSale[g];
    if(price<1||available<1)continue;
    int n=0,score=0;
    if(g==Resource::Food)
      n=std::min({4,supplies.meals.shortage(),available,budget/price}),score=100;
    else if(g==Resource::Wood)
      n=std::min({2,supplies.fuel.shortage(),available,budget/price}),score=50;
    else if(armament(g)&&!r.possessions[g]&&!r.equipped.pieces.has(g)&&r.pocket>=price&&
            (price<t.market.price[g]||!t.armoury[g])){
      n=1;score=10+int(hash(uint32_t(r.id+int(g)))%20);
    }
    if(n&&score>best)choice=g,best=score,cost=price*n,quantity=n;
  }
  if(!quantity)return;
  foreign.balance(side,choice)-=quantity;
  side.stock[3]+=cost;
  (armament(choice)?r.pocket:family.coins)-=cost;
  r.possessions[choice]+=quantity;
  r.tradeAfter=w.tick+day;
  report.purchases+=quantity;
  t.log(w.tick,r,Entry::TravelPurchase,choice,quantity,cost);
  foreign.record(w.tick,Entry::Sold,choice,quantity,cost);
}
bool Community::migrate(int player,Resident& r,Object& u){
  auto& t=towns[player];
  const int other=r.trip.partner;
  auto& host=towns[other];
  // Relocation needs two open borders, a genuine reason to leave,
  // somewhere to sleep and enough provisions to receive a new arrival.
  const int house=newHome(w,t,host,r,player);
  if(!house)return false;
  const int id=r.id;
  t.log(w.tick,r,Entry::Departed,Resource::Gold,0,r.pocket);
  Resident emigrant=std::move(r);
  t.adults.erase(t.adults.begin()+(&r-t.adults.data()));
  emigrant.family=int(host.families.size());
  emigrant.lastOuting=w.tick;emigrant.trip={};emigrant.manualUntil=0;
  emigrant.wayfarerUntil=w.tick+day;
  for(auto& piece:emigrant.clothes)if(piece.serial)piece.serial=host.textiles.nextItem++;
  auto& home=host.families.emplace_back();
  home.id=host.chest(house)->family=host.nextFamily++;
  home.house=house;
  home.coins=home.pantry=home.firewood=0;
  auto entry=std::ranges::lower_bound(host.adults,id,{},&Resident::id);
  host.adults.insert(entry,std::move(emigrant));
  --w.sides[player].population;++w.sides[other].population;
  u.home=u.travelBonus=0;
  u.tradePartner=-1;
  u.owner=other;w.issue(u,{});
  ++t.borders[other].moved;++host.borders[player].arrivals;
  host.log(w.tick,*host.find(id),Entry::Arrived,Resource::Gold,0,host.find(id)->pocket);
  pollFamilies(t);pollFamilies(host);
  w.notify(player,"A resident settled in "+w.config.slots[other].name+".",w.sides[player].capital);
  w.notify(other,"A new household settled here.",w.objects[home.house].p);
  return true;
}
// Evaluate agreements once per simulated second. One traveller per route
// keeps a small town staffed even when all four markets open at once.
void Community::borders(){
  if(w.tick%tickRate)return;
  for(int a=0;a<players;++a){
    auto& t=towns[a];
    for(int b=0;b<players;++b){
      if(a==b)continue;
      auto& link=t.borders[b];
      if(w.sides[a].defeated>=0||w.sides[b].defeated>=0){
        if(link.invited||link.proposed)pact(a,b,false);
        continue;
      }
      if(!w.config.slots[a].delegated())continue;
      // In time an ambitious council wants more from a rival than trade.
      const int last=w.config.slots[a].bot()&&w.config.map!=Map::Frontier?ambition(w.config.slots[a].seat).pacts:0;
      const bool closed=last&&w.tick>=last*day&&!w.allied(a,b);
      if(closed&&(link.signedPact()||link.invited)){
        if(!link.signedPact())w.notify(b,w.config.slots[a].name+" wants no trade pact.",w.sides[b].capital);
        pact(a,b,false);
        continue;
      }
      if(link.signedPact()){
        link.policy=botPolicy(w,a,t);
        continue;
      }
      if(link.proposed||link.until>w.tick||
         conflict(t,b)||conflict(towns[b],a)||t.watch.alert(w.tick))continue;
      if(link.invited&&(!w.config.slots[a].raiders()||w.allied(a,b)))pact(a,b,true);
      else if(w.tick>=day&&!(w.tick%day)&&w.allied(a,b)&&t.market.open&&towns[b].market.open)
        pact(a,b,true);
    }
  }
  for(int player=0;player<players;++player){
    if(w.sides[player].defeated>=0)continue;
    auto& t=towns[player];
    std::array<bool,players> away{};
    auto home=w.sides[player].capital;
    for(size_t i=0;i<t.adults.size();){
      auto& r=t.adults[i++];
      auto& trip=r.trip;
      if(!trip.active()||!w.valid(r.id))continue;
      auto& u=w.objects[r.id];
      const int other=trip.partner;
      away[other]=true;
      r.manualUntil=w.tick+tickRate*2;
      const bool borderClosed=!permitted(t.borders[other],towns[other].borders[player])||
        !w.valid(trip.site)||w.objects[trip.site].owner!=other||!w.objects[trip.site].complete()||
        w.sides[other].defeated>=0||!privateTime(t,r,u);
      auto go=[&](Point p){
        w.issue(u,{Task::Move,0,p});
        u.order.passage=int8_t(other);
      };
      if(trip.stage==Journey::Outward&&!borderClosed&&!t.watch.alert(w.tick)&&w.tick<trip.until){
        const auto& stop=w.objects[trip.site];
        if(!atStore(u,stop)||w.wallCover(u.p,stop.p)){
          if(u.order.task!=Task::Move)go(stop.p);
          continue;
        }
        w.issue(u,{Task::Guard,0,u.p});u.order.passage=int8_t(other);
        trip.stage=Journey::Meeting;
        trip.until=w.tick+4*tickRate;
        continue;
      }
      if(trip.stage==Journey::Meeting&&!borderClosed&&!t.watch.alert(w.tick)&&
         atStore(u,w.objects[trip.site])&&!w.wallCover(u.p,w.objects[trip.site].p)){
        if(w.tick<trip.until)continue;
        foreignMarket(player,r,u);
        if(migrate(player,r,u)){--i;continue;}
      }
      if(trip.stage!=Journey::Inward){
        trip.stage=Journey::Inward;trip.until=w.tick+3*day;
        go(home);
      }
      if(distance(u.p,home)<10.f||w.tick>=trip.until){
        trip={};r.manualUntil=0;r.lastOuting=w.tick;++r.outings;
        r.skills.learn(skillFor(Job::Trade),12,w.config.skills);
        w.issue(u,{});
      }else if(u.order.task!=Task::Move)go(home);
    }
    if(hour(w.tick)>=16||hour(w.tick)<6||t.watch.alert(w.tick)||t.adults.size()<4)continue;
    int count=int(std::ranges::count(away,true));
    for(int other=0;other<players&&count<std::max(1,int(t.adults.size())/10);++other){
      auto& link=t.borders[other];
      if(!permitted(link,towns[other].borders[player])||away[other]||w.tick<link.until)continue;
      int site=w.nearest(other,home,Kind::Market);
      if(!site)site=w.sides[other].base;
      if(!w.valid(site)||!w.objects[site].complete())continue;
      Resident* chosen=nullptr;
      int high=-1;
      for(auto& r:t.adults){
        auto& u=w.objects[r.id];
        if(!privateTime(t,r,u)||r.manualUntil||r.trip.active()||r.lastOuting+day/4>=w.tick||
           r.wayfarerUntil>w.tick||distance(home,u.p)>36.f)continue;
        auto& family=t.families[r.family];
        int score=(family.civic.unhappy()?20:0)+(!family.house?10:0)+
                  int(hash(uint32_t(r.id+other+w.tick/day))%9)+r.skills.level(Job::Trade);
        if(score>high)chosen=&r,high=score;
      }
      if(!chosen)continue;
      auto& r=*chosen;
      auto& u=w.objects[r.id];
      r.trip={Journey::Outward,other,site,w.tick+3*day};
      r.manualUntil=w.tick+2*tickRate;
      w.issue(u,{Task::Move,0,w.objects[site].p});
      u.order.passage=int8_t(other);
      link.until=w.tick+day;
      ++count;
    }
  }
}
} // namespace battle::rts
