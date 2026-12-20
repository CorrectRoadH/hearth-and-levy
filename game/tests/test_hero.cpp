#include "rts/session.hpp"
#include "town_fixture.hpp"
#include <chrono>
#include <thread>

using namespace town_test;

namespace {
void field(){
  Settings settings;
  settings.slots[0].hero=true;
  World w(settings,Community::found);
  Community town(w);
  const int id=town.view(0).hero.resident,other=town.view(0).adults.front().id;
  check(id&&id!=other&&w.objects[id].arms.weapon==Resource::Sword,"founding escort");
  auto& u=w.objects[id];
  auto ask=[&](HeroOrder action){return town.request(0,{Verb::Hero,int(action),id});};
  auto drive=[&](int keys,float yaw=0.f){
    check(town.request(0,{Verb::Direct,keys,id,{yaw,0}}).empty(),"direct control");
    town.step();
  };
  check(!town.request(0,{Verb::Possess,0,other}).empty(),"hero swapped to another resident");
  check(!town.request(0,{Verb::Project,int(House),0,u.p}).empty(),"hero spent public money");
  check(town.request(0,{Verb::Possess,0,id}).empty(),"enter as escort");
  check(!town.request(0,{Verb::Allocate,int(Resource::Wood),int(Allocation::Grant),{},
                         {id,0,w.sides[0].base},false,1}).empty(),"hero claimed town supplies");
  check(!town.request(0,{Verb::Counter,int(CounterAction::Export),0,{}, {id,0,w.sides[0].base}}).empty(),
        "hero commanded a town shipment");
  check(!ask(HeroOrder::Camp).empty(),"civilian placed camp");
  const int before=w.sides[0].population;
  auto actorCount=w.actors.size();
  auto outfit=u.outfit;
  auto location=u.p;
  check(ask(HeroOrder::Leave).empty(),"leave town");
  check(!ask(HeroOrder::Leave).empty(),"double leave");
  check(town.view(0).control.resident==id&&u.p==location&&u.owner==players&&u.controlled()&&
        w.sides[0].population==before-1&&w.sides[players].population==1&&w.actors.size()==actorCount&&
        u.arms.weapon==Resource::Sword&&u.outfit.worn==outfit.worn,"same body, same property");
  check(!ask(HeroOrder::Camp).empty(),"free camp");
  check(!ask(HeroOrder::Club).empty()&&!ask(HeroOrder::Pouch).empty(),"no free equipment");
  // An empty, walkable forest edge for deterministic distance and aiming.
  Point start{-82,76};
  u.p=u.prev=start;
  int tree=w.spawn(Tree,-1,start+Point{0,1.2f});
  int fruit=w.spawn(Berries,-1,start+Point{1.2f,0});
  for(int n=0;n<5;n++)drive(0);
  const int timber=w.objects[tree].amount,berries=w.objects[fruit].amount;
  for(int n=0;n<90;n++)drive(drive::Use);
  check(town.view(0).find(id)->possessions[Resource::Wood]==5&&w.objects[tree].amount==timber-5,"five timber");
  drive(0);
  check(ask(HeroOrder::Club).empty()&&u.arms.weapon==Resource::Stick&&
        town.view(0).find(id)->possessions[Resource::Wood]==4&&town.view(0).find(id)->possessions[Resource::Sword]==1,
        "craft a private club and stow the sword");
  check(!ask(HeroOrder::Weapon).empty(),"no instant gear swap");
  for(int n=0;n<tickRate;++n)drive(0);
  check(ask(HeroOrder::Weapon).empty()&&u.arms.weapon==Resource::Count,"stow club");
  for(int n=0;n<5;++n)drive(0);
  check(ask(HeroOrder::Weapon).empty()&&u.arms.weapon==Resource::Sword&&
        !town.view(0).find(id)->possessions[Resource::Sword]&&town.view(0).find(id)->possessions[Resource::Stick]==1,
        "draw the same sword");
  drive(0);
  for(int n=0;n<26;n++)drive(drive::Use,battle::pi*.5f);
  drive(0);
  check(w.objects[fruit].amount==berries-2&&town.view(0).find(id)->possessions[Resource::Food]==2,"two portions");
  check(ask(HeroOrder::Camp).empty(),"found a camp");
  int camp=town.view(0).hero.camp;
  check(camp&&w.valid(camp)&&!w.objects[camp].complete()&&!ask(HeroOrder::Camp).empty()&&
        !town.view(0).find(id)->possessions[Resource::Wood],"camp cost and ownership");
  const Point dir=(w.objects[camp].p-u.p).unit();
  const float yaw=std::atan2(dir.x,dir.z);
  u.p=u.prev=w.objects[camp].p-dir*(spec(Camp).radius+.58f);
  for(int n=0;n<170;n++)drive(drive::Use,yaw);
  check(w.objects[camp].complete(),"finish building by hand");
  drive(0,yaw);drive(drive::Use,yaw);drive(0,yaw);
  check(town.view(0).hero.food==2&&!town.view(0).find(id)->possessions[Resource::Food],"deposit once");
  check(ask(HeroOrder::Recruit).empty(),"recruit a volunteer");
  int recruit=town.banditFactions().groups[0].people.back().person.id;
  check(recruit!=id&&town.view(0).hero.followers==1&&!town.view(0).hero.food&&
        w.actors.size()==actorCount&&w.sides[0].population==before-2&&
        w.objects[recruit].owner==players&&!ask(HeroOrder::Recruit).empty(),"transfer never duplicates a recruit");
  auto& ally=w.objects[recruit];
  ally.prev=ally.p=u.p+Point{1,0};
  check(ask(HeroOrder::Advance).empty(),"advance");
  for(int i=0;i<6;++i)drive(0,yaw);
  check(ally.order.task==Task::AttackMove,"orders reach actual people");
  check(ask(HeroOrder::Hold).empty()&&ask(HeroOrder::Return).empty(),"recall");
  check(town.request(0,{Verb::Relinquish,0,id}).empty()&&!u.controlled(),"band overview");
  check(town.request(0,{Verb::Possess,0,id}).empty()&&u.controlled(),"return to hero");
  int foe=0;
  for(const auto& candidate:town.view(1).adults)
    if(!w.objects[candidate.id].load&&town.request(1,{Verb::Possess,0,candidate.id}).empty()){
      foe=candidate.id;
      break;
    }
  check(foe!=0,"select opponent");
  auto& attacker=w.objects[foe];
  u.hp=1;
  u.p=u.prev=start+Point{9,0};
  attacker.p=attacker.prev=u.p-Point{0,1.02f};
  w.rebuild();
  for(int n=0;n<22&&u.alive();++n){
    const int attack=n==5?drive::Attack:0;
    check(town.request(1,{Verb::Direct,attack,foe,{0,0}}).empty(),"duel with the band leader");
    drive(0);
  }
  check(!u.alive()&&town.view(0).hero.resident==recruit&&town.view(0).hero.followers==0&&
        !town.view(0).control.resident&&town.view(0).adults.front().id==recruit,"living successor");
  check(town.request(0,{Verb::Possess,0,recruit}).empty(),"control the successor");
  town.disconnect(0);
  check(!ally.controlled()&&town.view(0).hero.resident==0,"dropout hands back control");
}

void pouch(){
  Settings settings;
  settings.slots[0].hero=true;
  settings.fog=false;
  World w(settings,Community::found);
  Community town(w);
  const int id=town.view(0).hero.resident;
  auto& u=w.objects[id];
  auto order=[&](HeroOrder action){return town.request(0,{Verb::Hero,int(action),id});};
  auto step=[&](int keys,int ticks){
    for(int n=0;n<ticks;++n){
      check(town.request(0,{Verb::Direct,keys,id,{0.f,0.f}}).empty(),"control stone thrower");
      town.step();
    }
  };
  check(town.request(0,{Verb::Possess,0,id}).empty()&&order(HeroOrder::Leave).empty(),"leave for hills");
  check(!w.limitedSight(0)&&w.limitedSight(u.owner)&&!w.canopy.empty(),"independent band vision");
  u.p=u.prev=Point{-82,76};
  const int rock=w.spawn(Rock,-1,u.p+Point{0,2.2f});
  const int amount=w.objects[rock].amount;
  step(0,5);
  step(drive::Use,24);
  step(0,1);
  check(w.objects[rock].amount==amount-1&&town.view(0).find(id)->possessions[Resource::Stone]==1,
        "quarry one personal stone");
  check(order(HeroOrder::Pouch).empty()&&u.stones==stonePouch&&
        !town.view(0).find(id)->possessions[Resource::Stone],"split stone once");
  step(drive::Attack,9);
  step(0,25);
  check(u.stones==stonePouch-1,"consume a single missile");
  check(order(HeroOrder::Weapon).empty()&&u.arms.weapon==Resource::Count&&u.stones==0&&
        town.view(0).find(id)->possessions[Resource::Pebble]==stonePouch-1,"only unspent missiles return");
}

void replay(){
  Session s;
  s.settings.slots[0].hero=true;
  check(s.start(),"start solo hero");
  const int id=s.ledger()->hero.resident;
  auto act=[&](Command cmd){s.command(std::move(cmd));s.update(1./tickRate);};
  act({Verb::Possess,0,id});
  act({Verb::Hero,int(HeroOrder::Leave),id});
  act({Verb::Hero,int(HeroOrder::Hold),id});
  act({Verb::Relinquish,0,id});
  const auto hero=s.ledger()->hero;
  const auto digest=s.world->digest();
  const auto path=std::filesystem::temp_directory_path()/
      ("hero-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".town");
  check(hero.outlaw&&!std::filesystem::exists(path)&&s.save(path),"save independent hero");
  Session resumed;
  const bool loaded=resumed.load(path);
  std::filesystem::remove(path);
  check(loaded&&resumed.paused&&resumed.viewer()==players&&resumed.ledger()->hero==hero&&
        resumed.world->digest()==digest,"outlaw and orders survived replay");
  resumed.pause(false);
  resumed.command({Verb::Possess,0,id});
  resumed.update(1./tickRate);
  check(resumed.ledger()->control.resident==id,"resume in the same body");
  auto& w=*resumed.world;
  w.objects[w.sides[0].base].hp=0;
  resumed.update(1./tickRate);
  check(!w.finished()&&w.sides[0].defeated>=0,"the former town is not the outlaw faction");
  w.objects[w.sides[1].base].hp=0;
  resumed.update(1./tickRate);
  check(w.finished()&&w.winner==bandVictory(0),"the band can win");
}

void openings(){
  for(auto map:{Map::Plains,Map::Estuary,Map::Ridge,Map::Crossroads,Map::Frontier})
    for(unsigned seed:{7u,953u,10579u}){
      Settings s;
      s.seed=seed;
      s.map=map;
      for(int i=0;i<players;++i){
        auto& seat=s.slots[i];
        seat.team=i;
        seat.seat=Seat::Human;
        seat.hero=true;
      }
      World w(s,Community::found);
      Community town(w);
      for(int i=0;i<players;++i){
        const int id=town.view(i).hero.resident;
        check(id&&w.valid(id)&&w.objects[id].owner==i&&!town.view(i).hero.outlaw&&
              town.request(i,{Verb::Possess,0,id}).empty(),"hero on each map and seat");
      }
    }
}

void network(){
  Session host,guest;
  check(host.host(0,true),"open loopback");
  host.settings.slots[1].seat=Seat::Open;
  check(guest.join("127.0.0.1:"+std::to_string(host.port()),"Hero",Faction::Rome),"join");
  auto wait=[&](auto done){
    auto end=std::chrono::steady_clock::now()+std::chrono::seconds(6);
    while(!done()){
      host.update(0);guest.update(0);
      if(!guest.online())std::fprintf(stderr,"%s\n",guest.status.c_str());
      check(guest.online()&&std::chrono::steady_clock::now()<end,"lost hero guest");
      std::this_thread::yield();
    }
  };
  wait([&]{return guest.mode==Mode::Guest;});
  auto profile=guest.settings.slots[1];profile.hero=profile.ready=true;
  guest.ready(profile);
  wait([&]{return host.settings.slots[1].ready;});
  check(host.start()&&host.rate(4),"start");
  wait([&]{return guest.verified&&guest.speed==4;});
  check(guest.world->canopy.size()>100&&guest.world->canopy==host.world->canopy,"shared initial treeline");
  check(std::ranges::any_of(guest.world->canopy,[&](auto tree){
    return guest.world->sight[1].at(tree.p)==0&&!guest.world->valid(tree.id);
  }),"unscouted crowns do not create live objects");
  int id=guest.ledger()->hero.resident;
  check(id&&guest.ledger()->adults.size()>1,"town hero");
  auto turn=[&]{
    host.update(.01251);
    wait([&]{return guest.world->tick==host.world->tick;});
  };
  guest.command({Verb::Possess,0,id});
  for(int i=0;i<6&&!guest.ledger()->control.resident;++i)turn();
  check(guest.ledger()->control.resident==id&&host.speed==4,"enter without slowing");
  guest.command({Verb::Hero,int(HeroOrder::Leave),id});
  for(int i=0;i<6&&!guest.ledger()->hero.outlaw;++i)turn();
  check(guest.viewer()==players+1&&guest.ledger()->adults.size()==1&&guest.ledger()->control.resident==id&&
        guest.world->sides[1].stock==Stock{}&&guest.world->objects[id].owner==players+1,"new fog and private ledger");
  check(!host.ledger()->hero.resident&&!host.ledger()->hero.outlaw,"other player unchanged");
  const auto p=guest.world->objects[id].p;
  for(int i=0;i<20;++i){
    guest.command({Verb::Direct,drive::Forward,id,{1,0}});
    turn();
  }
  check(distance(p,guest.world->objects[id].p)>.4f&&guest.speed==4,"controlled outlaw moves at server rate");
  guest.command({Verb::Direct,drive::Attack,id,{1,0}});
  turn();
  guest.command({Verb::Direct,0,id,{1,0}});
  bool swung=false;
  for(int i=0;i<12;++i){turn();swung|=striking(guest.world->objects[id].stance);}
  check(swung,"outlaw swing replicated");
  guest.leave();
  for(int n=0;n<30&&host.world->objects[id].controlled();++n){host.update(.01251);std::this_thread::yield();}
  check(!host.world->objects[id].controlled(),"controller released after dropout");
}
}

int main(){
  try{field();pouch();replay();openings();network();}
  catch(const wire::Error&){check(false,"hero wire");}
  std::puts("Hero, faction, camp, followers and mixed LAN roles passed.");
}
