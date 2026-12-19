#include "council_fixture.hpp"
#include "rts/hydrology.hpp"
using namespace council_test;
namespace {
Settings coast(){
  auto s=config();
  s.map=Map::Estuary;s.seed=913;
  return s;
}
void here(World& w){
  w.managed=true;
  for(int i=2;i<players;++i)w.sides[i].defeated=0;
  for(int owner=0;owner<2;++owner){
    auto& side=w.sides[owner];
    Point centre=side.capital=owner?Point{73,63}:Point{-41,78};
    side.base=w.spawn(Town,owner,centre);
    side.stock={100,180,100,130};
    w.spawn(House,owner,centre+Point{-6,1});
    w.spawn(Worker,owner,centre+Point{6,0});
  }
}
void paired(World& w){
  here(w);
  w.spawn(Worker,0,w.sides[0].capital+Point{5,2});
}
struct Sea{
  World w;
  Community host{w};
  const TownView& t=host.view(0);
  int person=t.adults.back().id;
  int port=0;
  Object& rower=w.objects[person];
  int money=coins(w,host);
  const Skiff& boat()const{return *w.skiff(port);}
  const Resident& r()const{return *t.find(person);}
  explicit Sea(World::Layout layout=here):w(coast(),layout){
    auto pos=wharfSite(w,0,{-28,78},8);
    check(pos.has_value()&&landPassage(w.config,*pos),"no legal bank");
    auto legal=berth(w.config,*pos);
    check(legal&&navigableWater(w.config,legal->boat,1.f),"invalid berth");
    port=w.spawn(Wharf,0,*pos);
    check(host.request(0,{Verb::Hold,0,0,{}, {person}}).empty(),"hold rower");
    check(!host.request(1,cmd(Fishery::Launch)).empty(),"guest spent host timber");
    int timber=w.sides[0].stock[1];
    check(host.request(0,cmd(Fishery::Launch)).empty()&&w.sides[0].stock[1]==timber-Skiff::timber,
          "commission skiff");
    check(!host.request(0,cmd(Fishery::Launch)).empty()&&w.sides[0].stock[1]==timber-Skiff::timber,
          "double commissioned");
    check(!host.request(0,cmd(Fishery::Fish,*pos)).empty()&&!host.request(0,cmd(Fishery::Fish,{0,170})).empty(),
          "illegal land or unknown water accepted");
    check(host.request(0,{Verb::Assign,int(Job::Fish),0,{}, {person}}).empty(),"hire a fisher");
  }
  Command cmd(Fishery action, Point p={})const{
    return transmitted({Verb::Fishery,int(action),port,p});
  }
  void mirror(){
    for(int player=0;player<2;++player){
      World guest(w.config,[](World& x){x.managed=true;});
      TownView copy;
      auto data=snapshot(w,host.view(player),player);
      wire::Reader in(data.data);
      receiveView(in,guest,copy,player);
      if(player){
        const bool seen=w.skiff(port)&&boat().stage!=Sailing::Fitting&&w.sight[player].at(boat().p)==2;
        check(guest.boats.size()==size_t(seen)&&!guest.skiff(port)&&!copy.find(person),
              "fog leaked a vessel, berth or resident");
        if(seen)check(guest.boats.front().cargo==int(boat().cargo>0),"foreign catch quantity disclosed");
        if(!w.valid(person)||w.sight[player].at(rower.p)!=2)
          check(!guest.valid(person),"fog leaked rower");
      }else{
        const auto* replica=guest.skiff(port);
        if(w.skiff(port))
          check(replica&&replica->crew==boat().crew&&replica->stage==boat().stage&&
                replica->cargo==boat().cargo&&distance(replica->p,boat().p)<.02f,
                "crew, catch or progress missing from guest");
        else check(!replica,"lost vessel survived in the guest view");
        check(t.adults==copy.adults&&t.heldCoins==copy.heldCoins&&t.heldMeals==copy.heldMeals,
              "guest roster or wages differed");
        if(w.valid(person)&&rower.owner==0)
          check(guest.valid(person)&&guest.objects[person].afloat==rower.afloat,"missing rower");
      }
    }
  }
  void step(){
    host.step();
    check(coins(w,host)==money,"cruise duplicated wages");
    if(auto* helm=w.skiff(port);helm&&helm->afloat()){
      check(navigableWater(w.config,helm->p,.94f)&&rower.afloat&&!rower.inside&&rower.p==helm->p&&
            r().job==Job::Fish&&r().agreement.active(),"skiff grounded or lost the crew");
      check(distance(helm->prev,helm->p)<.15f,"discontinuous boat");
    }
  }
  template<class F>void until(F test){
    for(int tick=0;tick<Community::day&&!test();++tick)step();
    if(!test()){
      std::fprintf(stderr,"tick %d job %d active %d task %d inside %d stage %d crew %d cargo %d\n",
        w.tick,int(r().job),r().agreement.active(),int(rower.order.task),rower.inside,
        int(boat().stage),boat().crew,boat().cargo);
      check(false,"fishing shift stalled");
    }
  }
};
void catchAndCook(){
  Sea s;
  s.until([&]{return s.rower.inside==s.port;});
  check(s.boat().stage==Sailing::Fitting&&s.boat().remaining>0,"skiff with no work");
  s.mirror();
  s.until([&]{return s.boat().stage==Sailing::Outward;});
  s.mirror();
  s.until([&]{return s.boat().cargo>0;});
  check(!s.t.granary[Resource::Fish],"unlanded fish entered the kitchen");
  s.mirror();
  s.until([&]{return s.boat().stage==Sailing::Inward;});
  int haul=s.boat().cargo;
  check(haul>=6&&haul<=8&&s.w.shoals.size()==1&&s.w.shoals.front().caught==haul,
        "a net took fish without depleting the ground");
  check(s.host.request(0,{Verb::Reserve,int(Resource::Fish),haul}).empty()&&
        !s.t.market.wanted[Resource::Fish]&&!s.t.granary[Resource::Fish]&&
        !s.t.war.demand[warIndex(Resource::Food)].arriving,
        "a homebound catch should offset fresh orders without crediting food");
  s.mirror();
  s.until([&]{return !s.rower.afloat;});
  check(s.t.granary[Resource::Fish]==haul&&s.boat().trips==1&&s.boat().landed==haul&&
        !s.boat().cargo&&!s.r().agreement.active()&&landPassage(s.w.config,s.rower.p),
        "landing or pay missing");
  s.mirror();
  check(s.host.request(0,s.cmd(Fishery::Return)).empty(),"mooring hold");
  check(s.host.request(0,{Verb::Charter,int(Charter::Wages)}).empty()&&
        s.host.request(0,{Verb::Assign,int(Job::Cook),0,{}, {s.person}}).empty(),"hire rower as cook");
  s.until([&]{return s.r().job==Job::Cook&&s.r().agreement.active();});
  const auto& inputs=s.r().agreement.craft.inputs;
  check(inputs[Resource::Fish]==3&&inputs[Resource::Wood]==1&&
        s.t.granary[Resource::Fish]==haul-3&&!s.t.mealsCooked,"landed catch not reserved at hall");
  s.mirror();
  s.until([&]{return s.t.mealsCooked>0;});
  check(s.host.request(0,{Verb::Hold,0,0,{}, {s.person}}).empty()&&
        s.t.mealsCooked==6&&s.t.granary[Resource::Fish]==haul-3,"catch did not become one paid batch");
  s.mirror();
  s.until([&]{return s.w.shoals.empty();});
  check(!s.rower.afloat&&s.boat().hold&&s.boat().trips==1,"failed to rest fleet");
  std::printf("Skiff built, %d fish landed, paid once, fishing ground replenished at %.1fs.\n",haul,s.w.tick*tickSeconds);
}
int losses(const TownView& t,Resource good){
  int total=0;
  for(const auto& e:t.history)if(e.reason==Entry::Lost&&e.good==good)total+=e.quantity;
  return total;
}
void crewPriority(){
  Sea s(paired);
  // The volunteer occurs before the named fisher in the roster and
  // fishing pays enough to be their first choice.
  check(s.host.request(0,{Verb::Pledge,int(Job::Fish),5}).empty(),"fishing wage");
  s.until([&]{return s.boat().crew!=0;});
  check(s.boat().crew==s.person&&s.r().choice==Job::Fish,"volunteer displaced an appointed fisher");
  s.mirror();
}
void unavailableFisher(){
  Sea s(paired);
  const int first=s.t.adults.front().id;
  check(s.host.request(0,{Verb::Pledge,int(Job::Fish),5}).empty(),"fishing incentive");
  check(s.host.request(0,{Verb::Possess,0,s.person}).empty(),"possess appointee");
  for(int n=0;n<2*tickRate&&!s.boat().crew;++n)s.step();
  check(s.rower.controlled()&&s.boat().crew==first&&s.t.find(first)->agreement.publicWork(),
        "unavailable appointee blocked a volunteer");
  s.mirror();
}
void pendingDelivery(){
  Sea s(paired);
  const int volunteer=s.t.adults.front().id;
  const int tree=s.w.spawn(Tree,-1,s.w.sides[0].capital+Point{0,14});
  s.w.sight[0].reveal(s.w.objects[tree].p,3);
  check(s.host.request(0,s.cmd(Fishery::Return)).empty()&&
        s.host.request(0,{Verb::Hold,0,0,{}, {volunteer}}).empty()&&
        s.host.request(0,{Verb::Target,0,tree,{}, {s.person}}).empty(),"set up a real delivery");
  s.until([&]{return s.rower.load&&s.r().agreement.stage==Delivery::Returning;});
  const int ticket=s.r().agreement.ticket;
  check(s.host.request(0,{Verb::Assign,int(Job::Fish),0,{}, {s.person}}).empty()&&
        s.host.request(0,{Verb::Pledge,int(Job::Fish),5}).empty()&&
        s.host.request(0,{Verb::Release,0,0,{}, {volunteer}}).empty()&&
        s.host.request(0,s.cmd(Fishery::Resume)).empty(),"open berth during delivery");
  for(int n=0;n<2*tickRate&&!s.boat().crew;++n)s.step();
  check(s.boat().crew==volunteer&&s.r().choice==Job::Fish&&s.r().agreement.ticket==ticket&&
        s.rower.load&&s.rower.cargo==Resource::Wood,"appointment lost existing cargo or blocked a shift");
  s.mirror();
}
void damagedWharf(){
  Sea s(paired);
  s.until([&]{return s.boat().cargo>=2;});
  const int timber=s.w.sides[0].stock[1];
  s.w.objects[s.port].hp/=2;
  auto& fisher=*const_cast<TownView&>(s.t).find(s.person);
  fisher.offences=2;
  check(!s.host.request(0,{Verb::Justice,int(Justice::Exile),0,{}, {s.person}}).empty()&&
        s.rower.afloat&&s.boat().crew==s.person,"exile stranded a crew at sea");
  s.mirror();
  s.until([&]{return !s.rower.afloat;});
  check(s.boat().trips==1&&s.boat().landed>=6&&!losses(s.t,Resource::Fish)&&
        !losses(s.t,Resource::Wood)&&s.w.sides[0].stock[1]==timber,
        "a damaged but standing wharf lost a hull or failed to receive its catch");
  s.mirror();
}
void shoreExile(){
  Sea s(paired);
  s.until([&]{return s.rower.inside==s.port;});
  const int timber=s.w.sides[0].stock[1], remaining=s.boat().remaining;
  auto& r=*const_cast<TownView&>(s.t).find(s.person);
  r.offences=2;
  check(s.host.request(0,{Verb::Justice,int(Justice::Exile),0,{}, {s.person}}).empty(),
        "shore worker could not be expelled");
  check(!s.boat().crew&&!s.t.find(s.person)&&bandit(s.rower.owner)&&s.rower.active(),
        "exiled shipwright stayed on the crew list");
  s.mirror();
  const int replacement=s.t.adults.front().id;
  check(s.host.request(0,{Verb::Assign,int(Job::Fish),0,{}, {replacement}}).empty(),"replacement worker");
  for(int n=0;n<3*tickRate&&!s.boat().crew;++n)s.host.step();
  check(s.boat().crew==replacement&&s.boat().remaining<=remaining&&s.w.sides[0].stock[1]==timber,
        "replacement restarted the hull or paid twice");
  s.mirror();
}
void alarmAtSea(){
  Sea s;
  s.until([&]{return s.boat().cargo>=2;});
  const int catchSize=s.boat().cargo,ticket=s.r().agreement.ticket;
  auto& side=s.w.sides[0];
  side.warning=s.w.tick+1;
  side.alarm=s.w.objects[s.port].p;
  s.w.objects[s.port].hp/=2;
  s.rower.hurt=s.w.tick;
  for(int n=0;n<tickRate&&!s.t.watch.alert(s.w.tick);++n)s.step();
  s.step();
  check(s.boat().stage==Sailing::Inward&&s.r().agreement.ticket==ticket&&
        s.r().post.duty!=Duty::Shelter,"shore alarm evicted a rower at sea");
  s.mirror();
  s.until([&]{return !s.rower.afloat;});
  check(s.boat().landed==catchSize&&s.boat().trips==1&&s.t.granary[Resource::Fish]==catchSize,
        "a recalled boat lost its paid catch");
  s.mirror();
}
void lostWharf(bool taken){
  Sea s;
  s.until([&]{return s.boat().cargo>=2;});
  const int catchSize=s.boat().cargo, timber=s.w.sides[0].stock[1];
  auto& wharf=s.w.objects[s.port];
  const auto before=s.boat().p;
  if(taken)wharf.owner=1;
  else wharf.hp=0;
  s.step();
  check(s.boat().stage==Sailing::Inward&&distance(s.boat().p,before)<.15f,
        "loss of wharf stranded or teleported the rower");
  if(taken){
    check(!s.host.request(1,s.cmd(Fishery::Resume)).empty(),"new owner commandeered the returning boat");
    s.w.sight[0].reveal(wharf.p,12);
    s.w.sight[1].reveal(s.boat().p,12);
  }
  check(s.host.request(0,{Verb::Reserve,int(Resource::Fish),12}).empty()&&
        s.t.market.wanted[Resource::Fish]>=12,"lost berth still forecast a delivery");
  s.mirror();
  s.until([&]{return !s.rower.afloat;});
  check(s.rower.active()&&s.w.nav.clear(s.rower.p)&&landPassage(s.w.config,s.rower.p)&&
        !s.w.skiff(s.port)&&!s.r().agreement.active()&&!s.t.heldCoins&&!s.t.heldMeals,
        "crew failed to return to dry land or release pay");
  check(!s.t.granary[Resource::Fish]&&!s.host.view(1).granary[Resource::Fish]&&
        losses(s.t,Resource::Fish)==catchSize&&losses(s.t,Resource::Wood)==Skiff::timber&&
        s.w.sides[0].stock[1]==timber,"lost wharf credited fish or billed another boat");
  s.mirror();
}
void crewLoss(bool surrender){
  Sea s(paired);
  s.until([&]{return s.boat().cargo>=2;});
  const int haul=s.boat().cargo,timber=s.w.sides[0].stock[1];
  if(surrender){
    check(s.host.request(0,{Verb::Surrender}).empty(),"surrender at sea");
  }else{
    s.rower.hp=0;
    s.step();
  }
  check(!s.w.valid(s.person)&&!s.t.find(s.person)&&!s.rower.afloat&&!s.w.skiff(s.port),
        "a dead rower still owned a vessel");
  check(losses(s.t,Resource::Fish)==haul&&losses(s.t,Resource::Wood)==Skiff::timber&&
        !s.t.granary[Resource::Fish]&&s.w.sides[0].stock[1]==timber,
        "sunken skiff duplicated materials or delivered fish");
  s.mirror();
}
void emergency(){
  Sea s;
  s.until([&]{return s.boat().stage==Sailing::Nets;});
  check(!s.host.request(0,{Verb::Possess,0,s.person}).empty(),"walked on water");
  check(s.host.request(0,{Verb::FieldOrder,int(FieldOrder::Muster),0,{}, {s.person}}).empty(),
        "cannot recall active rower");
  check(s.boat().stage==Sailing::Inward&&s.rower.afloat,"rower teleported");
  s.until([&]{return !s.rower.afloat;});
  check(s.rower.levy&&s.r().directed&&!s.r().agreement.active()&&!s.t.granary[Resource::Fish],
        "override lost or invented cargo");
  s.mirror();
}
}
int main(){
  catchAndCook();
  emergency();
  crewPriority();
  unavailableFisher();
  pendingDelivery();
  damagedWharf();
  alarmAtSea();
  shoreExile();
  lostWharf(false);
  lostWharf(true);
  crewLoss(false);
  crewLoss(true);
}
