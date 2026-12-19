#include "town_fixture.hpp"
#include "town/siege.hpp"

using namespace town_test;
namespace {
Settings siegeMap(){
  auto s=config();
  s.fog=false;
  return s;
}
void sync(const World& world,const Community& host,int player,World& guest,TownView& mirror){
  auto packet=snapshot(world,host.view(player),player);
  wire::Reader read(packet.data);
  receiveView(read,guest,mirror,player);
}
struct TrainingGround {
  World w{siegeMap(),[](World& map){
    village(map);
    for(int owner:{0,1}){
      const auto p=map.sides[owner].capital+Point{0,-11};
      map.spawn(Armoury,owner,p);
      for(int i=-1;i<=1;i++)map.spawn(Guard,owner,p+Point{float(i),5});
    }
  }};
  Community host{w};
  const TownView& t=host.view(0);
  Realm& side=w.sides[0];
  int yard=w.nearest(0,side.capital,Armoury);
  std::vector<int> team;
  TrainingGround(){
    for(auto& r:t.adults)if(siegeEligible(w,r))team.push_back(r.id);
    check(team.size()==3&&yard,"missing crew");
  }
  Command order()const{return {Verb::Train,int(Ram),yard,{},team};}
  void muster(){
    side.stock={120,180,30,140};
    const auto fee=spec(Ram).cost;
    const auto before=side.stock;
    auto msg=host.request(0,order());
    check(msg.empty(),msg.c_str());
    check(side.stock[1]+fee[1]==before[1]&&side.stock[3]+fee[3]==before[3],"unpaid engine");
    check(!host.request(0,order()).empty(),"crew or yard used twice");
    check(!host.request(0,{Verb::Possess,0,team.front()}).empty(),"crew in first person");
  }
  int assemble(){
    muster();
    for(int tick=0;tick<tickRate*spec(Ram).seconds-1;++tick)host.step();
    check(!w.count(0,Ram),"instant engine");
    for(int tick=0;tick<18*tickRate&&!w.count(0,Ram);++tick)host.step();
    const int id=w.nearest(0,side.capital,Ram);
    if(!id){
      const auto& shop=w.objects[yard];
      std::fprintf(stderr,"Armoury %d has %d ticks left.\n",yard,shop.amount);
      for(auto key:team){
        const auto& u=w.objects[key];
        std::fprintf(stderr,"Crew %d post %d inside %d task %d at %.2fm, order %.2fm.\n",key,
                     t.find(key)->post.site,u.inside,int(u.order.task),distance(u.p,shop.p),distance(u.order.p,shop.p));
      }
    }
    check(id&&w.objects[id].sheltered.size()==3,"engine not staffed");
    for(auto key:team)check(w.objects[key].inside==id&&siegePost(w,*t.find(key))==id,"crew left behind");
    return id;
  }
};

void procurement(){
  TrainingGround g;
  auto& side=g.side;
  auto& host=g.host;
  const auto start=side.stock;
  check(!host.request(0,g.order()).empty(),"unfunded engine");
  check(side.stock==start,"failed cost consumed supplies");
  side.stock={120,180,30,140};
  auto cmd=g.order();
  cmd.ids[2]=cmd.ids[0];
  check(!host.request(0,cmd).empty(),"duplicate used as third man");
  cmd.ids[2]=host.view(1).adults.back().id;
  check(!host.request(0,cmd).empty(),"rival conscripted");
  cmd.ids[2]=g.t.adults.front().id;
  check(!host.request(0,cmd).empty(),"untrained volunteer as crew");
  cmd=g.order();
  cmd.target=g.w.nearest(1,g.w.sides[1].capital,Armoury);
  check(!host.request(0,cmd).empty(),"foreign yard used");
  wire::Writer send(wire::Message::Order);
  send.command(g.order());
  wire::Reader read(send.data);
  auto remote=read.command();
  read.finish();
  check(remote.verb==Verb::Train&&remote.ids==g.team&&remote.target==g.yard&&remote.value==int(Ram),
        "siege order lost in transit");
  g.muster();
  World owner(siegeMap(),[](World& m){m.managed=true;});
  World observer(siegeMap(),[](World& m){m.managed=true;});
  TownView mine,theirs;
  g.host.step();
  sync(g.w,host,0,owner,mine);
  sync(g.w,host,1,observer,theirs);
  check(owner.objects[g.yard].amount==spec(Ram).seconds*tickRate&&observer.valid(g.yard)&&
        !observer.objects[g.yard].amount,"private assembly progress leaked");
  check(host.request(0,{Verb::FieldOrder,int(FieldOrder::Release),0,{},g.team}).empty(),"cancel crew");
  check(side.stock[1]==180&&side.stock[3]==140&&!g.w.objects[g.yard].amount,"refund more or less than once");
}

void clearances(){
  Navigation nav;
  for(int i=1;i<int(edge);++i)for(float side:{-1.f,1.f})nav.obstacle({.5f,.5f+i*side},.28f);
  Point left{-6.5f,.5f},right{6.5f,.5f};
  Route route;
  check(!nav.find(left,right,route,0,Passage::Siege),"ram used a handcart alley");
  auto visits=nav.visits;
  check(!nav.find(right,left,route,0,Passage::Siege)&&nav.visits==visits,"siege route flooded twice");
  auto stage=nav.stagingPoint(left,right,Passage::Siege);
  check(nav.separated(left,right,Passage::Siege)&&!nav.separated(left,right)&&
        stage.x<0&&stage.x>left.x&&nav.clear(stage,Passage::Siege),
        "crew did not stage on its side of a narrow gate");
  check(nav.find(left,right,route,0,Passage::Cart)&&nav.find(left,right,route,0),
        "a siege obstacle blocked ordinary traffic");
  nav.rebuild();
  check(nav.find(left,right,route,0,Passage::Siege),"obsolete siege obstacle");
}

void march(){
  TrainingGround g;
  auto& w=g.w;
  auto& host=g.host;
  const auto people=g.t.adults.size();
  const int population=g.side.population;
  const int engine=g.assemble();
  auto& ram=w.objects[engine];
  check(g.side.population==population&&g.t.adults.size()==people,"crew counted as additional people");
  World guest(siegeMap(),[](World& m){m.managed=true;});
  TownView mirror;
  sync(w,host,0,guest,mirror);
  for(int id:g.team)check(siegePost(guest,*mirror.find(id))==engine&&guest.objects[id].inside==engine,
                          "guest missing its own crew");
  World observer(siegeMap(),[](World& m){m.managed=true;});
  TownView rival;
  sync(w,host,1,observer,rival);
  check(observer.valid(engine),"visible siege engine missing on rival");
  for(int id:g.team)check(!observer.valid(id)&&!rival.find(id),"rival could inspect hidden siege crew");
  const auto dest=Point{-13,-12};
  check(host.request(0,{Verb::FieldOrder,int(FieldOrder::Move),0,dest,g.team}).empty(),"move rejected");
  check(ram.order.task==Task::Move,"crew received three orders instead of moving the ram");
  for(int tick=0;tick<30*tickRate&&distance(ram.p,dest)>1.f;++tick)host.step();
  check(distance(ram.p,dest)<1.1f,"engine did not march");
  const auto barrier=w.spawn(Gate,1,dest+Point{7,0});
  auto& door=w.objects[barrier];
  door.angle=door.lastAngle=battle::pi*.5f;
  w.rebuild();
  const auto intact=door.hp;
  check(host.request(0,{Verb::FieldOrder,int(FieldOrder::Attack),barrier,{}, {g.team.back()}}).empty(),
        "single crew attack refused");
  for(int tick=0;tick<15*tickRate&&door.hp==intact;++tick)host.step();
  check(door.gate==Object::gateTicks&&door.hp<intact&&distance(door.p,ram.p)<3.2f,
        "funded carriage did not strike a closed gate at its physical reach");
  check(host.request(0,{Verb::FieldOrder,int(FieldOrder::Release),0,{},g.team}).empty(),"disband crew");
  check(!w.valid(engine)&&g.side.population==population,"equipment loss killed occupants");
  for(auto key:g.team)check(w.objects[key].active()&&!siegePost(w,*g.t.find(key)),"occupant trapped");
  host.step();
  sync(w,host,0,guest,mirror);
  check(!guest.valid(engine)&&guest.objects[g.team.front()].active(),"disbanded ram remained on guest");
}

void loss(bool disconnect){
  TrainingGround g;
  const int original=g.side.population;
  const int engine=g.assemble();
  auto& w=g.w;
  if(disconnect)g.host.disconnect(0);
  else{
    auto& ram=w.objects[engine];
    ram.hp=1;
    int enemy=w.spawn(Guard,1,ram.p+Point{.54f,-.87f});
    check(w.apply(1,{Verb::Target,0,engine,{}, {enemy}}).empty(),"hostile strike rejected");
    for(int tick=0;tick<4*tickRate&&w.valid(engine);++tick)g.host.step();
  }
  check(!w.valid(engine)&&original==g.side.population,"lost a household with the machine");
  for(auto key:g.team)
    check(w.objects[key].active()&&!siegePost(w,*g.t.find(key)),"crew lost with machine");
}
}
int main()try{
  clearances();
  procurement();
  march();
  loss(true);
  loss(false);
  std::puts("Siege crew recruitment, travel, field orders, release and owner snapshot passed.");
  return 0;
}catch(const wire::Error&){
  std::fputs("Siege command or private town snapshot rejected.\n",stderr);
  return 1;
}
