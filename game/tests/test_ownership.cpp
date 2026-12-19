#include "town_fixture.hpp"

using namespace town_test;
namespace {
void personalAndTown(){
  Game g;
  g.keepBystanders=true;
  int tree=g.w.nearest(-1,g.u.p,Tree);
  int wood=g.side.stock[1],before=g.w.objects[tree].amount;
  g.personal(Job::Timber);
  g.until([&]{return g.u.load==3;});
  check(g.r().agreement.personal()&&g.u.cargo==Resource::Wood,"private gathering");
  check(g.w.objects[tree].amount==before-3&&g.side.stock[1]==wood,"harvest once");
  g.set(Job::Stone);
  int ticket=g.r().agreement.ticket;
  check(ticket&&g.u.order.task==Task::Deposit&&g.u.load==3,"reassignment erased load");
  g.set(Job::Food);
  check(g.r().agreement.ticket==ticket&&g.r().agreement.personal(),"changed owner in transit");
  g.until([&]{return !g.u.load;});
  check(g.r().possessions[Resource::Wood]==3&&g.side.stock[1]==wood,"wrong destination for private load");
  check(g.family().coins==18&&g.t.heldCoins==0,"unearned wages");
  g.send({Verb::Charter,int(Charter::Wages)});
  g.send({Verb::Pledge,int(Job::Timber),4});
  g.set(Job::Timber);
  g.until([&]{return g.r().agreement.active();});
  check(g.t.heldCoins==6&&g.side.stock[3]==94&&g.r().agreement.coins==6,"wage not reserved");
  g.send({Verb::Pledge,int(Job::Timber),0});
  g.send({Verb::Charter,int(Charter::Commons)});
  g.until([&]{return g.r().agreement.stage==Delivery::Returning;});
  check(g.u.load==14&&g.side.stock[1]==wood&&g.family().coins==18,"premature payment");
  g.personal(Job::Food);
  g.until([&]{return !g.u.load;});
  check(g.family().coins==24&&g.t.heldCoins==0&&g.side.stock[1]==wood+14,"contract payment");
  check(g.r().possessions[Resource::Wood]==3&&g.w.objects[tree].amount==before-17,"mixed stores");
  check(g.logged(Entry::Gathered)&&g.logged(Entry::Stored)&&g.logged(Entry::Wages),"audit trail");
}
void civicAndCancelled(){
  Game g;
  g.keepBystanders=true;
  g.set(Job::Food);
  g.step(tickRate);
  check(g.r().agreement.pact==Pact::Service&&g.t.heldMeals==1&&g.side.stock[0]==79,"duty provisions");
  g.set(Job::Stone);
  check(!g.t.heldMeals&&g.side.stock[0]==80&&g.family().pantry==5,"meal refund");
  g.until([&]{return g.r().services==1;});
  check(g.family().pantry==6&&g.side.stock[2]==59&&g.t.heldMeals==0,"service settlement");
  g.set(Job::Timber);
  g.until([&]{return g.u.load==1;});
  check(g.t.heldCoins==2,"second shift should be paid");
  g.stop();
  g.until([&]{return !g.u.load;});
  check(g.side.stock[1]==111&&g.family().coins==18&&g.r().credit>0,"recall paid full shift");
  g.send({Verb::Charter,int(Charter::Wages)});
  g.side.stock[3]=0;g.purse=coins(g.w,g.host);
  g.set(Job::Timber);g.step(tickRate*2);
  check(!g.r().agreement.active()&&!g.t.heldMeals&&!g.t.heldCoins,"unfunded contract");
}
void mineAndTraining(){
  Game g;
  g.keepBystanders=true;
  g.spawn(Forge,{0,-9});g.spawn(Barracks,{-9,-6});
  g.set(Job::Ore);g.step(tickRate);
  check(!g.r().agreement.active()&&!g.side.ore,"ore mined without mine");
  g.spawn(Depot,{4,10});
  g.until([&]{return g.side.ore==14;});
  check(g.side.stock[3]==100,"ore changed to coins");
  g.set(Job::Smith);
  g.until([&]{return g.u.inside!=0;});
  check(g.side.ore==10&&g.side.stock[1]==108&&!g.t.armoury[Resource::Sword],"smith's inputs");
  g.stop();
  check(g.side.ore==14&&g.side.stock[1]==110&&!g.t.armoury[Resource::Sword]&&!g.u.inside,"cancelled forge");
  g.set(Job::Smith);
  g.until([&]{return g.t.armoury[Resource::Sword]==1;});
  g.set(Job::Watch); // Release a possible second contract on the same tick.
  check(g.side.ore==10&&g.side.stock[1]==108,"forge used inputs twice");
  g.until([&]{return g.u.inside!=0;});
  check(!g.t.armoury[Resource::Sword]&&g.r().agreement.training()&&g.u.kind==Worker,"kit not locked during training");
  g.stop();check(g.t.armoury[Resource::Sword]==1,"kit refund");
  g.set(Job::Watch);
  g.until([&]{return g.u.kind==Guard;});
  check(!g.t.armoury[Resource::Sword]&&g.u.id==g.id&&g.side.trained==0,"equipped new person");
  g.send({Verb::Release,0,0,{},{g.id}});
  check(g.r().visit.action==Allocation::Discharge&&g.r().equipped.loan(Resource::Sword)&&
        !g.t.armoury[Resource::Sword],"kit credited before hand-in");
  g.until([&]{return !g.r().visit.active();});
  check(g.u.kind==Worker&&g.t.armoury[Resource::Sword]==1,"failed to return kit");
}
void forestAndRaid(){
  Game g;
  auto known=[&]{return std::ranges::count_if(g.w.sight[0].tiles,[](int v){return v>0;});};
  int count=int(known());
  g.personal(Job::Explore);g.step(tickRate);
  check(g.r().job==Job::Explore&&g.u.order.task==Task::Move,"free exploration");
  g.until([&]{return known()>count+28;});
  check(g.side.stock[3]==100&&g.side.collected==Stock{},"scouting minted produce");
  g.side.warning=g.w.tick;
  g.step(tickRate*2);
  check(g.family().memory>25&&g.r().job!=Job::Explore,"roaming through a raid");
}
void deathAndHouseholds(){
  Game g;
  // The second walk can cross the other workers' original hold boundary.
  g.keepBystanders=true;
  g.personal(Job::Timber);
  g.until([&]{return g.r().possessions[Resource::Wood]==7;});
  g.send({Verb::Charter,int(Charter::Wages)});
  g.set(Job::Stone);
  g.until([&]{return g.u.load>=2;});
  auto kin=std::ranges::find_if(g.t.adults,[&](const Resident& a){return a.id!=g.id&&a.family==g.r().family;});
  check(kin!=g.t.adults.end(),"founder household");
  int heir=kin->id,house=g.family().id,neighbour=g.t.families[1].id;
  g.u.hp=0;g.step(tickRate);
  check(!g.t.find(g.id)&&!g.t.heldCoins&&!g.u.load&&g.logged(Entry::Lost),"unsettled death");
  check(g.t.find(heir)->possessions[Resource::Wood]==7&&g.t.families.front().id==house,"private inheritance");
  g.w.objects[heir].hp=0;g.step(tickRate);
  check(g.t.families.size()==1&&g.t.families.front().id==neighbour&&g.t.adults.front().family==0,
    "family reindex");
  check(g.t.families.front().coins==36&&g.side.stock[3]==100,"town took a private estate");
}
void houseLostWhileReturning(){
  Game g;
  g.personal(Job::Stone);g.until([&]{return g.u.order.task==Task::Deposit;});
  int home=g.family().house;
  check(home&&g.u.order.target==home,"private delivery home");
  g.w.objects[home].hp=0;
  g.until([&]{return !g.u.load;});
  check(g.r().possessions[Resource::Stone]==7&&g.side.stock[2]==45,"damage changed title");
}
void adversarial(){
  Game g;
  int opponent=g.host.view(1).adults[0].id;
  for(Command c:std::vector<Command>{
    {Verb::Reserve,256,0},{Verb::Charter,256},{Verb::TradePolicy,2},{Verb::TimeOff,256,0,{},{g.id}},
    {Verb::Assign,int(Job::Timber),0,{},{g.id,opponent}},{Verb::Assign,1,0,{},{g.id,g.id}},
    {Verb::Target,0,g.side.base,{},{g.id},true},{Verb::Buy,int(Resource::Gold),1,{},{g.side.base}},
    {Verb::Pledge,int(Job::Explore),1},{Verb::Train,int(Worker),0,{},{g.side.base}}})
    check(!g.host.request(0,c).empty(),"invalid command accepted");
  check(g.r().choice==Job::Auto&&g.u.order.task==Task::Guard,"invalid group partially applied");
  g.personal(Job::Timber);
  g.until([&]{return g.u.load==2;});
  auto before=g.r();
  check(!g.host.request(0,{Verb::Go,0,0,{1,1},{g.id}}).empty()&&g.r()==before,"move redirected goods");
  int tick=g.w.tick;g.w.step();
  check(g.w.tick==tick,"managed world ran without authority");
}
}
int main(){
  personalAndTown();civicAndCancelled();mineAndTraining();forestAndRaid();deathAndHouseholds();
  houseLostWhileReturning();adversarial();
  std::puts("Private stores, public contracts, civic duty, training, exploration, estates and orders passed.");
}
