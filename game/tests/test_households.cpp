#include "town_fixture.hpp"
#include "rts/homes.hpp"
using namespace town_test;
namespace {
using namespace battle::people;
void mirror(Game& g){
  World replica(config(),[](World& w){w.managed=true;});
  TownView t;
  auto packet=snapshot(g.w,g.t,0);
  wire::Reader reader(packet.data);
  receiveView(reader,replica,t,0);
  check(t.homes==g.t.homes&&t.adults==g.t.adults&&t.families==g.t.families,"private house inventory");
  check(t.sowings==g.t.sowings&&t.mealsCooked==g.t.mealsCooked&&t.harvests==g.t.harvests&&
        t.granary==g.t.granary,"granary snapshot");
  for(int id:g.w.structures){
    const auto& farm=g.w.objects[id];
    if(farm.owner||farm.kind!=Farm||!farm.alive())continue;
    auto& field=replica.objects[id].field;
    check(field.planted==farm.field.planted&&field.plan==farm.field.plan&&field.ready==farm.field.ready&&
          field.sower==farm.field.sower&&field.harvests==farm.field.harvests,"field in guest");
  }
}
Command transfer(int id,int house,Resource g,int n,Allocation mode){
  return {Verb::Allocate,int(g),int(mode),{},{id,house},false,n};
}
void stores(){
  Game g;
  g.keepBystanders=true;
  g.spawn(Market,{0,10});g.spawn(Farm,{7,-11});
  g.send({Verb::Reserve,int(Resource::Stone),30});
  g.step(tickRate);
  int home=g.family().house;
  // Isolate the manual orders from automatic shopping by the other resident.
  Command local{Verb::Household,int(HouseRule::Trade),int(Shopping::Closed),{},{home}};
  local.serial=g.family().id;
  g.send(local);
  check(g.t.homes.size()==2&&g.t.chest(home)->family==g.family().id,"house assignment");
  auto move=[&](Resource item,int n,Allocation mode){
    g.send(transfer(g.id,home,item,n,mode));
    check(g.r().visit.active(),"transfer skipped visit");
    auto destination=g.r().visit.destination;
    g.until([&]{return g.u.inside==destination;});
    if(mode==Allocation::ProvisionHome){
      check(!g.t.chest(home)->used(),"remote provision");
      g.until([&]{return g.u.inside==home;});
      check(!g.t.chest(home)->used(),"provision bypassed handling");
    }
    mirror(g);
    g.until([&]{return !g.r().visit.active();});
  };
  move(Resource::Wood,20,Allocation::ProvisionHome);
  move(Resource::Stone,10,Allocation::Grant);
  move(Resource::Stone,10,Allocation::Deposit);
  check(g.side.stock[1]==90&&g.side.stock[2]==35&&g.t.chest(home)->used()==30,"allocation duplicated stores");
  int other=g.t.families[1-g.r().family].house;
  int foe=g.host.view(1).adults.front().id;
  for(auto c:{transfer(g.id,other,Resource::Wood,1,Allocation::Withdraw),
              transfer(foe,home,Resource::Stone,2,Allocation::Grant),
              transfer(g.id,home,Resource::Wood,3,Allocation::ProvisionHome),
              transfer(g.id,home,Resource::Gold,1,Allocation::Grant),
              transfer(g.id,home,Resource::Shirt,1,Allocation::Grant),
              transfer(g.id,home,Resource::Food,0,Allocation::Grant),
              transfer(g.id,home,Resource::Stone,11,Allocation::Withdraw),
              transfer(g.id,home,Resource::Stone,1,Allocation::StockPantry)})
    check(!g.host.request(0,c).empty(),"invalid allocation accepted");
  mirror(g);
  move(Resource::Stone,3,Allocation::Withdraw);
  move(Resource::Wood,2,Allocation::StockPantry);
  check(g.family().firewood==2&&g.r().possessions[Resource::Stone]==3&&g.t.chest(home)->used()==25,
        "private stores");
  g.send({Verb::Reserve,int(Resource::Stone),40});
  int price=g.t.market.price[Resource::Stone];
  int purse=g.family().coins;
  move(Resource::Stone,1,Allocation::Sell);
  check(g.side.stock[2]==36&&g.family().coins==purse+price,"family selling to town");
  int newPrice=g.t.market.price[Resource::Stone];
  move(Resource::Stone,2,Allocation::Buy);
  check(g.family().coins==purse+price-2*newPrice&&g.r().possessions[Resource::Stone]==4,"family buying from town");
  int hall=g.spawn(Hall,{0,-10});
  g.step(tickRate);
  check(g.family().house==hall&&g.t.chest(hall)->used()==25&&!g.t.chest(home)->used(),"moving household");
  check(!g.host.request(0,transfer(g.id,home,Resource::Stone,2,Allocation::Withdraw)).empty(),"stale home");
  int manor=g.spawn(Manor,{-14,0});
  g.step(tickRate);
  check(g.family().house==manor&&g.t.chest(manor)->used()==25,"manor move");
  mirror(g);
  // Observe the salvaged estate before the next scheduled collection.
  // Destruction on the collection tick also assigns the replacement house.
  if((g.w.tick+1)%tickRate==0)g.step();
  g.w.objects[manor].hp=0;
  g.step();
  check(!g.family().house&&!g.t.chest(manor)&&g.family().inheritance[Resource::Wood]==18,"lost property");
  mirror(g);
  g.step(tickRate);
  check(g.r().possessions[Resource::Wood]==18&&g.r().possessions[Resource::Stone]==11,"salvage duplication");
  check(coins(g.w,g.host)==g.purse,"allocation coin conservation");
}
void thresholds(){
  // Every facade, including the recessed Roman and Greek entrances, has
  // a real doorway. Test the route in both directions with a rotated site.
  for(int design=0;design<5;++design)for(int variant=0;variant<3;++variant){
    Game g;
    auto faction=Faction(design%3);
    g.w.config.slots[0].faction=faction;
    for(auto id:g.w.structures){
      auto& b=g.w.objects[id];
      if(b.owner==0&&residence(b.kind))b.hp=0;
    }
    int id=g.spawn(design<3?House:design==3?Hall:Manor,{-11,-8});
    auto& b=g.w.objects[id];
    b.angle=b.lastAngle=.391f*(design*3+variant);
    b.housePlan=uint8_t(variant);
    g.w.rebuild();
    // Stock was granted at camp before any house was allocated.
    g.send(transfer(g.id,0,Resource::Stone,2,Allocation::Grant));
    g.step(tickRate);
    check(g.family().house==id,"first house assignment");
    mirror(g);
    g.until([&]{return !g.r().visit.active();});
    check(g.r().possessions[Resource::Stone]==2,"lost a grant on move-in");
    g.send(transfer(g.id,id,Resource::Stone,2,Allocation::Deposit));
    g.until([&]{return g.u.inside==id;});
    check(distance(g.u.p,homeDoor(b,faction))<.11f,"missed the entrance");
    check(!g.u.active()&&!g.t.chest(id)->used(),"deposited before arrival");
    mirror(g);
    g.until([&]{return !g.r().visit.active();});
    check(g.u.doorway==-id&&g.t.chest(id)->used()==2,"failed to exit through front door");
    // A long walk around a manor can finish on a scheduling tick. A new
    // shift then sends this worker across town before the return visit.
    // Isolate the doorway round trip from that unrelated contract.
    if(g.r().agreement.active())g.stop();
    g.send(transfer(g.id,id,Resource::Stone,2,Allocation::Withdraw));
    g.until([&]{return g.u.inside==id;});
    g.stop();
    check(!g.r().visit.active()&&g.t.chest(id)->used()==2&&!g.r().possessions[Resource::Stone],
          "cancelled collection lost goods");
    g.until([&]{return !g.u.doorway;});
    check(g.w.nav.clear(g.u.p)&&g.u.active(),"resident stranded in walls");
    mirror(g);
  }
  Game g;
  g.step(tickRate);
  g.w.tick=Community::day*3/4-1;
  g.step();
  g.until([&]{return g.u.inside==g.family().house;});
  check(!g.r().visit.active()&&!g.r().agreement.active(),"night rest");
  mirror(g);
  g.w.tick=Community::day-1;
  g.step();
  g.until([&]{return !g.u.inside&&!g.u.doorway;});
  check(g.w.nav.clear(g.u.p),"morning departure");
}
void restrictions(){
  Game g;g.keepBystanders=true;g.step(tickRate);
  int male=0,female=0;
  for(auto& r:g.t.adults){
    auto body=bodyFor(g.w.config.seed+r.id);
    if(body==Body::Female)female=r.id;else male=r.id;
    Command invalid{Verb::Commission,1,0,{},{r.id}};
    invalid.style.fit=body==Body::Female?Body::Male:Body::Female;
    check(!g.host.request(0,invalid).empty(),"wrong fit ordered");
    invalid.style.fit=body;g.send(invalid);
  }
  check(male&&female,"fixture needs two fits");
  for(auto role:{Job::Watch,Job::Archer}){
    check(!g.host.request(0,{Verb::Assign,int(role),0,{},{male,female}}).empty(),"invalid enlistment");
    check(g.t.find(male)->choice==Job::Auto,"partial enlistment");
  }
  // Make a real kit first, then allocate it into the woman's bag. Wearing
  // and owning the same item have different rules.
  g.spawn(Forge,{0,-9});g.spawn(Depot,{4,10});
  g.set(Job::Ore);g.until([&]{return g.side.ore>=4;});
  g.set(Job::Smith);g.until([&]{return g.t.armoury[Resource::Sword]>0;});
  auto& person=*g.t.find(female);
  int house=g.t.families[person.family].house;
  g.send(transfer(female,house,Resource::Sword,1,Allocation::Grant));
  g.until([&]{return !person.visit.active();});
  check(person.possessions[Resource::Sword]==1&&!person.privateWeapon(),"cannot own an unequipped kit");
  check(!g.host.request(0,{Verb::Assign,int(Job::Watch),0,{},{female}}).empty(),"private kit bypassed restriction");
  mirror(g);
}
void fieldToTable(){
  Game g;
  g.keepBystanders=true;
  int plot=g.spawn(Farm,{0,10});
  auto& farm=g.w.objects[plot];
  g.step(tickRate);
  check(!farm.amount&&farm.field.empty(),"free harvest");
  check(!g.host.request(1,{Verb::CropPlan,int(Resource::Barley),plot}).empty(),"foreign field");
  check(!g.host.request(0,{Verb::CropPlan,int(Resource::Cloth),plot}).empty(),"planted cloth");
  g.send({Verb::CropPlan,int(Resource::Peas),plot});
  g.send({Verb::Target,0,plot,{},{g.id}});
  check(farm.field.sower==g.id&&g.t.granary[Resource::Peas]==3,"reserve seed");
  mirror(g);g.stop();
  check(!farm.field.sower&&farm.field.empty()&&g.t.granary[Resource::Peas]==4,"seed refund");
  g.set(Job::Sow);
  g.until([&]{return g.t.sowings==1;});
  check(farm.field.planted==Resource::Peas&&farm.field.ready-g.w.tick==22*tickRate&&!farm.amount,"sowing");
  g.send({Verb::CropPlan,int(Resource::Barley),plot});
  g.set(Job::Food);
  g.step(21*tickRate);
  check(!farm.amount&&farm.field.planted==Resource::Peas,"changed crop already growing");
  g.step(tickRate);
  check(farm.amount==18&&farm.field.mature(g.w.tick),"first yield");
  mirror(g);
  // A lone harvester can carry the last load home on the following morning.
  g.until([&]{return g.t.harvests==1&&g.t.granary[Resource::Peas]==21;},Community::day/tickRate);
  check(farm.field.empty()&&!farm.amount,"duplicated harvest");
  g.set(Job::Cook);g.until([&]{return g.r().agreement.active()&&g.r().job==Job::Cook;});
  check(g.t.granary[Resource::Peas]==17,"recipe inputs");
  g.stop();check(g.t.granary[Resource::Peas]==21,"cancelled cooking");
  g.set(Job::Cook);g.until([&]{return g.t.mealsCooked>0;});
  check(g.t.mealsCooked==6,"recipe yield");
  g.set(Job::Sow);g.until([&]{return g.t.sowings>=2;});
  check(farm.field.planted==Resource::Barley,"rotation");
  mirror(g);
}
void skills(){
  LifeSkills miner,child;SkillRules policy{4,3,35};
  for(int i=0;i<25;i++)miner.learn(Skill::Mining,25,policy);
  check(miner.total()==3&&miner.rate(Job::Ore)==121&&!miner.practice[int(Skill::Mining)],"per skill limit");
  child.inherit(miner,35,policy);
  check(!child.total(),"inheritance threshold");
  child.inherit(miner,34,policy);child.inherit(miner,0,policy);child.inherit(miner,0,policy);
  check(child.total()==2&&child.valid(policy),"unbounded birth bonuses");
  for(int i=0;i<12;i++)child.learn(Skill(i%skillCount),100,policy);
  check(child.total()==4&&child.valid(policy),"lifetime cap");
  Game g;
  g.keepBystanders=true;
  g.set(Job::Timber);g.step(tickRate);g.stop();
  check(g.r().skills==LifeSkills{},"practised without working");
  g.set(Job::Timber);
  g.until([&]{return g.r().skills.total()>0;},80);
  check(g.r().skills.rate(Job::Timber)==107,"work did not train skill");
  mirror(g);
  auto settings=config();settings.skills={5,3,100};
  World w(settings,Community::found);
  Community host(w);
  int inherited=0;
  auto& t=host.view(0);
  for(int i=0;i<5*Community::day;i++){
    host.step();
    if(w.tick%Community::day)continue;
    for(auto& family:t.families)for(auto& baby:family.children){
      check(baby.skills.valid(settings.skills)&&baby.skills.inherited==baby.skills.rank,"invalid birth");
      if(baby.skills.total())++inherited;
    }
  }
  check(inherited>0&&t.adultsGrown,"natural inheritance");
  check(std::ranges::any_of(t.adults,[](auto& r){return r.born>0&&r.parents[0]&&r.parents[1]&&
      std::ranges::any_of(r.skills.inherited,[](int n){return n!=0;});}),"coming of age lost inherited skill");
}
}
int main(){
  stores();thresholds();restrictions();fieldToTable();skills();
  std::puts("Housing, allocation, farming, fit rules, lifetime skill caps and family inheritance passed.");
}
