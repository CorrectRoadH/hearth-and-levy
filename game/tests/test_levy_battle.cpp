#include "council_fixture.hpp"
#include <chrono>
#include <set>

using namespace council_test;

namespace {
void position(Object& u,Point p){
  u.p=u.prev=u.anchor=p;
  u.velocity={};
}
Command order(FieldOrder action,std::vector<int> people,int target=0,Point p={}){
  return transmitted({Verb::FieldOrder,int(action),target,p,std::move(people)});
}
void privateWeapon(Resource weapon,Kind technique){
  CouncilGame g;
  auto& town=const_cast<TownView&>(g.t);
  auto it=std::ranges::find_if(town.adults,[&](const Resident& r){return jobAllowed(Job::Archer,g.w.personSeed(r.id));});
  check(it!=town.adults.end(),"missing recruit");
  auto& r=*it;
  auto& actor=g.w.objects[r.id];
  auto& rival=g.w.objects[g.host.view(1).adults.front().id];
  r.possessions[weapon]=1;
  position(actor,{-5,14});
  position(rival,{5,14});
  g.step(5);
  check(!g.host.request(0,order(FieldOrder::Attack,{r.id},town.adults.back().id)).empty(),"own resident targeted");
  g.send(order(FieldOrder::Attack,{r.id},rival.id));
  check(actor.levy&&actor.kind==Worker&&actor.attackKind()==technique&&
        actor.arms.weapon==weapon&&r.equipped.ownsWeapon()&&!r.possessions[weapon],
        "direct order skipped private militia weapon");
  check(g.w.power(actor)==spec(technique).attack*3/4&&actor.cooldown()==spec(technique).cooldown+3,
        "volunteer lost weapon technique or received free training");
  g.mirror();
  const int hp=rival.hp;
  bool release=false;
  for(int i=0;i<tickRate*8&&rival.hp==hp;++i){
    g.step();
    for(const auto& shot:g.w.missiles)if(shot.from==actor.id)release=true;
  }
  check(release==(weapon==Resource::Bow)&&rival.hp==hp-g.w.damage(actor,rival),"incorrect contact or damage");
  g.send(order(FieldOrder::Release,{r.id}));
  check(!actor.levy&&actor.arms.empty()&&!r.equipped.ownsWeapon()&&r.possessions[weapon]==1,
        "private weapon lost or duplicated on discharge");
  g.mirror();
}

void improvisedFight(FieldRole role,bool eligibleForWatch){
  CouncilGame g;
  auto& t=const_cast<TownView&>(g.t);
  auto member=std::ranges::find_if(t.adults,[&](const auto& r){
    return jobAllowed(Job::Archer,g.w.personSeed(r.id))==eligibleForWatch;
  });
  check(member!=t.adults.end(),"missing resident");
  auto& r=*member;
  auto& u=g.w.objects[r.id];
  auto& v=g.w.objects[g.host.view(1).adults.front().id];
  const bool pebble=role==FieldRole::Thrower, club=role==FieldRole::Club;
  const auto gear=pebble?Resource::Pebble:club?Resource::Stick:Resource::Count;
  if(pebble||club)++r.possessions[gear];
  g.send(order(FieldOrder::Arm,{r.id},int(role)));
  g.until([&]{return !r.equipping;},2);
  check(u.levy&&u.arms.weapon==gear&&u.arms.coat==Resource::Count&&!u.shield()&&
        g.w.power(u)==(pebble?6:club?8:5)&&u.cooldown()==(pebble?22:club?19:16),
        "civilian weapon strength, animation speed or unearned armour");
  const int target=g.w.sides[1].base;
  check(!g.w.damage(u,g.w.objects[target]),"improvised siege damage");
  position(u,{0,14});
  position(v,{pebble?5.7f:club?1.49f:1.13f,14});
  u.angle=u.lastAngle=battle::pi*.5f;
  g.w.rebuild();
  g.step(5);
  g.send(order(FieldOrder::Attack,{u.id},v.id));
  const int hp=v.hp, strength=g.w.power(u), duration=u.cooldown();
  g.until([&]{return u.swing>=0;},2);
  const int release=contactTick(u);
  g.step(release-1);
  check(v.hp==hp&&g.w.missiles.empty()&&u.stones==int(pebble),"premature civilian contact");
  g.step();
  check(std::abs(actionPhase(u,float(g.w.tick))-battle::contact)<.001f,"civilian hit not at animation contact");
  if(pebble){
    check(g.w.missiles.size()==1&&g.w.missiles[0].stone&&g.w.missiles[0].damage==strength&&
          u.throwing()&&u.loosedStone&&!u.stones&&r.equipped.pieces.empty()&&u.cooldown()==duration,
          "last stone consumed at wrong time");
    g.mirror();
    g.step(duration-release-1);
    check(u.loosedStone&&u.throwing()&&u.swing>=0&&u.cooldown()==duration,"truncated civilian follow-through");
  }
  check(v.hp==hp-strength&&g.w.shafts.empty(),"incorrect improvised contact damage");
  if(pebble){
    g.until([&]{return v.hp<hp-strength;},5);
    check(g.w.missiles.empty()&&g.w.shafts.empty()&&u.bare()&&!u.throwing()&&
          v.hp==hp-strength-spec(Worker).attack,"empty pouch did not transition to a punch");
  }
  g.send(order(FieldOrder::Release,{u.id}));
  check(r.possessions[Resource::Stick]==int(club)&&!r.possessions[Resource::Pebble]&&!u.stones&&
        !u.levy&&u.arms.empty(),"standing down returned a spent stone or lost the stick");
  g.mirror();
}

void isolatedStone(){
  // A world without a Community has no private ledger callback. It must
  // nevertheless spend ammunition and never create an embedded arrow.
  World w(config(),[](World& world){village(world);world.managed=false;});
  int id=w.nearest(0,w.sides[0].capital,Worker);
  int rival=w.nearest(1,w.sides[1].capital,Worker);
  auto& actor=w.objects[id];
  auto& v=w.objects[rival];
  position(actor,{0,14});
  position(v,{0,20});
  actor.levy=true;
  actor.arms.weapon=Resource::Pebble;
  actor.stones=1;
  w.rebuild();
  w.sight[0].reveal(v.p,9);
  check(w.apply(0,{Verb::Target,0,rival,{},{id}}).empty(),"standalone order rejected");
  int hp=v.hp;
  for(int i=0;i<2*tickRate&&v.hp==hp;++i)w.step();
  check(!actor.stones&&actor.bare()&&v.hp==hp-6&&w.shafts.empty(),"standalone throw charged incorrectly");
}

enum class Response { Idle, Walking, Held, Directed, Fleeing };
void selfDefence(Response case_){
  CouncilGame g;
  auto& u=g.u;
  auto& r=const_cast<Resident&>(g.r());
  auto& v=g.w.objects[g.host.view(1).adults.front().id];
  position(u,{0,14});
  position(v,{0,15.08f});
  u.angle=u.lastAngle=0;
  v.angle=v.lastAngle=battle::pi;
  g.w.rebuild();
  g.step(5);
  const auto direct=[&](int keys){
    check(g.host.request(1,{Verb::Direct,keys,v.id,{battle::pi,0}}).empty(),"hostile melee command");
    g.step();
  };
  check(g.host.request(1,{Verb::Possess,0,v.id}).empty(),"aggressor control");
  direct(drive::Attack);
  direct(0);
  g.step(contactTick(v)-1);
  const Point goal{8,14};
  if(case_!=Response::Held)g.send({Verb::Release,0,0,{},{u.id}});
  if(case_==Response::Directed)g.send({Verb::Go,0,0,goal,{u.id}});
  if(case_==Response::Walking||case_==Response::Fleeing)u.order={Task::Move,0,goal};
  if(case_==Response::Fleeing){
    u.urgent=true;
    r.post={Duty::Shelter,g.side.base,g.w.tick+tickRate*6};
  }
  const int hp=v.hp;
  g.step();
  const bool able=case_==Response::Idle||case_==Response::Walking;
  check(u.hp==u.maxHp-spec(Worker).attack&&u.countering()==able,"retaliation ignored a civilian's orders");
  if(able){
    check(!u.levy&&u.enemy==v.id&&u.order.target==v.id,"retaliation enlisted a civilian or targeted a bystander");
    g.until([&]{return !u.countering();},2);
    check(v.hp==hp-spec(Worker).attack&&!u.enemy&&!u.levy,"counterstrike chased, failed or persisted");
    if(case_==Response::Walking)
      check(u.order.task==Task::Move&&u.order.p==goal,"lost original walk after defensive strike");
  }else{
    g.step(tickRate);
    check(v.hp==hp,"forced a fleeing or ordered worker into combat");
  }
}

void rearRank(bool sign){
  CouncilGame g;
  auto& home=const_cast<TownView&>(g.t);
  auto& archer=*std::ranges::find_if(home.adults,[&](const Resident& r){return jobAllowed(Job::Archer,g.w.personSeed(r.id));});
  auto& line=home.adults[home.adults.front().id==archer.id?1:0];
  auto& bow=g.w.objects[archer.id];
  auto& front=g.w.objects[line.id];
  auto& target=g.w.objects[g.host.view(1).adults.front().id];
  archer.possessions[Resource::Bow]=1;
  line.possessions[Resource::Sword]=1;
  position(bow,{-5,14});
  position(front,{0,14});
  position(target,{5,14});
  g.send(order(FieldOrder::Muster,{archer.id,line.id}));
  check(g.host.request(1,order(FieldOrder::Muster,{target.id})).empty(),"rival volunteer");
  g.until([&]{return !g.w.missiles.empty();},4);
  auto shot=g.w.missiles.front();
  check(shot.from==bow.id&&shot.target==target.id&&bow.strike==battle::Strike::overhead,
        "volley not lifted over own militia");
  if(sign){
    Command deal{Verb::Relations,int(Relations::FreeTrade),1};
    deal.rate=1;
    g.send(transmitted(deal));
    deal.target=0;
    check(g.host.request(1,transmitted(deal)).empty(),"truce while arrow airborne");
    check(!g.host.request(0,order(FieldOrder::Attack,{bow.id},target.id)).empty(),"could attack truce partner");
  }
  g.until([&]{return g.w.missiles.empty();},4);
  check(front.hp==front.maxHp&&target.hp==target.maxHp-(sign?0:g.w.damage(bow,target)),
        "friendly fire, missed volley or damage after truce");
  g.mirror();
}

void lostSight(){
  CouncilGame g;
  auto& rival=g.w.objects[g.host.view(1).adults.front().id];
  position(g.u,{-5,14});
  position(rival,{5,14});
  g.step(4);
  g.send(order(FieldOrder::Attack,{g.id},rival.id));
  g.step();
  auto last=rival.p;
  position(rival,{47,50});
  g.step(5);
  check(!g.w.visible(0,rival)&&!g.u.enemy&&g.u.order.task==Task::AttackMove&&distance(g.u.order.p,last)<.1f,
        "tracked a target through fog");
  check(!g.host.request(0,order(FieldOrder::Attack,{g.id},rival.id)).empty(),"accepted an unseen target");
}

void answerThreat(bool focus){
  CouncilGame g;
  auto& rival=g.w.objects[g.host.view(1).adults.front().id];
  position(g.u,{-3,14});
  auto& house=g.w.objects[g.w.spawn(House,1,{0,14})];
  auto& r=const_cast<Resident&>(g.r());
  r.possessions[Resource::Sword]=1;
  g.step(4);
  g.send(focus?order(FieldOrder::Attack,{g.id},house.id):order(FieldOrder::Advance,{g.id},0,{15,14}));
  g.until([&]{return house.hp<house.maxHp;},4);
  position(rival,g.u.p+Point{0,1.3f});
  check(g.host.request(1,order(FieldOrder::Muster,{rival.id})).empty(),"flank defence");
  g.step(2*tickRate);
  if(focus)
    check(g.u.enemy==house.id&&rival.hp==rival.maxHp,"threat discarded explicit focus fire");
  else
    check(g.u.enemy==rival.id&&rival.hp<rival.maxHp,"advance ignored the blade in reach");
}

void ramAtGate(){
  CouncilGame g;
  int door=g.w.spawn(Gate,0,{0,15});
  auto& gate=g.w.objects[door];
  gate.angle=gate.lastAngle=battle::pi*.5f;
  // An open route exists around the end of this half-built curtain.
  // The ram has a tower in sight as the gate closes across its orders.
  for(float z:{12.24f,17.76f}){
    auto& wall=g.w.objects[g.w.spawn(Palisade,0,{0,z})];
    wall.angle=wall.lastAngle=gate.angle;
  }
  g.w.spawn(Tower,0,{-4,15});
  int ram=g.w.spawn(Ram,1,{7.5f,15});
  g.w.rebuild();
  check(g.w.apply(1,{Verb::AttackMove,0,0,{-10,15},{ram}}).empty(),"ram march");
  g.until([&]{return gate.hp<gate.maxHp;},8);
  check(gate.gate==Object::gateTicks&&g.w.objects[ram].enemy==door,"ram bypassed the blocked gateway");
}

void founders(){
  World w(config(),Community::found);
  Community host(w);
  const auto& home=host.view(0);
  std::vector<int> party;
  int bow=0,sword=0;
  for(const auto& r:home.adults){
    if(r.possessions[Resource::Bow])bow=r.id;
    if(r.possessions[Resource::Sword])sword=r.id;
    party.push_back(r.id);
  }
  check(bow&&sword&&home.find(bow)->family!=home.find(sword)->family&&
        !home.armoury[Resource::Bow]&&!home.armoury[Resource::Sword],
        "founder weapons are not two families' private property");
  check(host.request(0,order(FieldOrder::Patrol,party,0,w.sides[0].capital+Point{9,0})).empty(),
        "founders could not patrol");
  check(w.objects[bow].bow()&&w.objects[bow].arms.coat==Resource::HideCoat&&
        w.objects[sword].arms.weapon==Resource::Sword,"patrol did not use the founding families' equipment");
  for(int id:party)if(id!=bow&&id!=sword)check(w.objects[id].arms.empty(),"free weapon on a civilian");
  check(host.request(0,order(FieldOrder::Release,party)).empty(),"founders could not stand down");
  check(home.find(bow)->possessions[Resource::Bow]==1&&home.find(bow)->possessions[Resource::HideCoat]==1&&
        home.find(sword)->possessions[Resource::Sword]==1,"release lost family property");
}

Command reassign(int actor,Verb verb){
  return transmitted({verb,verb==Verb::Assign?int(Job::Timber):0,0,{},{actor}});
}

void legacyService(Verb action){
  CouncilGame g;
  auto& r=const_cast<Resident&>(g.r());
  ++r.possessions[Resource::Sword];
  g.send(order(FieldOrder::Muster,{g.id}));
  check(g.u.levy&&r.equipped.ownsWeapon()&&!r.possessions[Resource::Sword],"missing personal blade");
  g.send(reassign(g.id,action));
  g.send(reassign(g.id,action));
  check(!r.directed&&!g.u.levy&&r.fieldRole==FieldRole::None&&r.equipped.pieces.empty()&&g.u.arms.empty()&&
        r.possessions[Resource::Sword]==1&&!g.t.armoury[Resource::Sword],
        "old job order lost, stranded or duplicated a personal weapon");
  g.mirror();
}

void recallVolunteer(Verb verb,FieldOrder field=FieldOrder::Release){
  CouncilGame g;
  auto& t=const_cast<TownView&>(g.t);
  auto& r=*t.find(g.id);
  ++r.possessions[Resource::Sword];
  g.step();
  g.send(order(FieldOrder::Muster,{g.id}));
  // Last volunteer of a food expedition, before any goods are collected.
  r.directed=false;
  r.manualUntil=0;
  r.post={Duty::Expedition};
  auto& c=t.war;
  c.stage=WarStage::March;
  c.sent=c.minimum;
  c.away=1;
  c.reason=Resource::Food;
  c.rival=1;
  c.observed=0;
  c.site=Town;
  c.objective=g.w.sides[1].capital;
  c.serial=c.since=g.w.tick;
  c.until=g.w.tick+Community::day;
  c.declarations=1;
  g.w.sight[0].tiles[Vision::cell(c.objective)]=1;
  g.mirror();
  const Point move=g.side.capital+Point{9,-3};
  if(verb==Verb::FieldOrder)g.send(order(field,{g.id},0,move));
  else if(verb==Verb::Assign||verb==Verb::TimeOff||verb==Verb::Release)g.send(reassign(g.id,verb));
  else g.send(transmitted({verb,0,0,move,{g.id}}));
  const bool recalledToArms=verb==Verb::FieldOrder&&field==FieldOrder::Advance;
  check(!c.away&&!c.carried&&c.stage==WarStage::Recover&&c.outcome==WarOutcome::Recalled&&
        r.post.duty!=Duty::Expedition&&g.u.levy==recalledToArms&&r.equipped.ownsWeapon()==recalledToArms&&
        r.fieldRole==(recalledToArms?FieldRole::Levy:FieldRole::None)&&
        r.possessions[Resource::Sword]==int(!recalledToArms)&&!t.armoury[Resource::Sword],
        "volunteer remained on campaign or lost ownership when reassigned");
  if(verb==Verb::Assign)check(r.choice==Job::Timber,"volunteer's new job was lost");
  g.mirror();
}

void cartLoan(bool recall){
  CouncilGame g;
  auto& t=const_cast<TownView&>(g.t);
  const int yard=g.spawn(Armoury,{-1,11});
  const int market=g.spawn(Market,{0,-9});
  g.spawn(Farm,{-8,-8});
  g.send({Verb::Charter,int(Charter::Wages)});
  g.send({Verb::Reserve,int(Resource::Wood),125});
  g.step(tickRate);
  ++t.armoury[Resource::Sword];
  g.send(transmitted({Verb::Ordnance,int(Ordnance::Borrow),int(Resource::Sword),{},{g.id}}));
  g.until([&]{return !g.r().visit.active();});
  const auto bearingLoan=[&]{
    return g.r().equipped.loan(Resource::Sword)&&g.u.arms.weapon==Resource::Sword&&
           !g.r().possessions[Resource::Sword]&&!t.armoury[Resource::Sword];
  };
  check(bearingLoan(),"personal loan never left the counter");
  g.send({Verb::Sell,int(Resource::Stone),5,{},{market}});
  g.send({Verb::TradeOffice,int(TradeOrder::Appoint),g.id});
  g.set(Job::Trade);
  g.until([&]{return g.u.kind==Trader&&g.u.load;});
  check(bearingLoan(),"loading a cart confiscated a loan");
  if(recall)g.send(order(FieldOrder::Move,{g.id},0,g.side.capital+Point{5,-3}));
  else g.until([&]{return g.side.trips>0;},60);
  check(g.u.kind==Worker&&bearingLoan(),"parking a cart credited an unreturned loan");
  g.send(order(FieldOrder::Muster,{g.id}));
  check(g.u.levy&&bearingLoan(),"mustering a borrower duplicated the loan");
  g.send(order(FieldOrder::Move,{g.id},0,g.side.capital+Point{-7,14}));
  g.until([&]{return distance(g.u.p,g.w.objects[yard].p)<5;});
  g.send(reassign(g.id,Verb::Release));
  check(g.r().visit.destination==yard&&bearingLoan(),"expected a walk to the nearest armoury");
  g.w.objects[yard].hp=0;
  g.w.rebuild();
  g.step();
  check(g.r().visit.destination==g.side.base&&bearingLoan(),"lost yard did not divert the original loan");
  g.mirror();
  g.until([&]{return !g.r().visit.active();});
  check(!g.r().equipped.borrowed&&g.u.arms.empty()&&!g.u.levy&&!g.r().possessions[Resource::Sword]&&
        t.armoury[Resource::Sword]==1,"diverted loan was lost or returned twice");
  g.mirror();
}

void yardReturn(Verb action,bool automatic=false){
  CouncilGame g;
  auto& town=const_cast<TownView&>(g.t);
  auto& r=*std::ranges::find_if(town.adults,[&](const Resident& r){
    return jobAllowed(Job::Watch,g.w.personSeed(r.id));
  });
  auto& soldier=g.w.objects[r.id];
  const int yard=g.spawn(Armoury,{-1,11});
  ++r.possessions[Resource::Gambeson];
  ++town.armoury[Resource::Sword];
  ++town.armoury[Resource::Shield];
  g.send(order(FieldOrder::Arm,{r.id},int(FieldRole::Sword)));
  g.until([&]{return soldier.kind==Guard;});
  g.send(order(FieldOrder::Move,{r.id},0,g.side.capital+Point{17,13}));
  g.until([&]{return distance(soldier.p,g.w.objects[yard].p)>9;});
  const auto out=r.equipped;
  check(out.loan(Resource::Sword)&&out.loan(Resource::Shield)&&out.pieces.has(Resource::Gambeson)&&
        !out.loan(Resource::Gambeson),"expected a mix of public and private kit");
  if(automatic){
    // The watch reviews surplus posts at daybreak. Return the trained
    // guard to the ordinary rota, leaving the actual loadout intact.
    g.w.tick=Community::day*3-1;
    r.directed=false;
    r.fieldRole=FieldRole::None;
    r.post={};
    r.manualUntil=0;
    r.nextPay=g.w.tick+Community::day/4;
    g.step();
  }else g.send(reassign(r.id,action));
  check(r.visit.action==Allocation::Discharge&&r.equipped==out&&!town.armoury[Resource::Sword]&&
        !town.armoury[Resource::Shield]&&!r.possessions[Resource::Gambeson],
        "equipment teleported to the town");
  g.mirror();
  if(!automatic){
    check(!g.host.request(0,reassign(r.id,action)).empty()&&r.equipped==out,"second discharge duplicated issue");
    g.send(transmitted({Verb::Stop,0,0,{},{r.id}}));
    check(!r.visit.active()&&r.equipped==out&&!town.armoury[Resource::Sword],"cancelled return banked a loan");
    g.send(reassign(r.id,action));
  }
  g.until([&]{return soldier.inside==r.visit.destination&&r.visit.insideSince>=0;});
  check(r.equipped==out&&!town.armoury[Resource::Sword],"loan credited before physical hand-in");
  g.until([&]{return !r.visit.active();});
  check(soldier.kind==Worker&&!soldier.levy&&!r.directed&&r.equipped.pieces.empty()&&
        town.armoury[Resource::Sword]==1&&town.armoury[Resource::Shield]==1&&!town.armoury[Resource::Gambeson]&&
        r.possessions[Resource::Gambeson]==1,"mixed ownership was lost at the yard");
  check(r.choice==(action==Verb::Assign?Job::Timber:Job::Auto)&&
        (action!=Verb::TimeOff||r.freeUntil>g.w.tick),"post-service assignment lost");
  g.mirror();
}

// A real opening on the full map. Give the attacking households a known
// spread of private kit and the defending council two swords, no soldiers.
// Neither side receives a position, target or combat result through fog.
void assault(){
  auto settings=config();
  settings.seed=2187;
  settings.slots[1].seat=Seat::Normal;
  World w(settings,Community::found);
  Community host(w);
  auto& town=const_cast<TownView&>(host.view(0));
  auto& defender=const_cast<TownView&>(host.view(1));
  defender.armoury[Resource::Sword]=2;
  std::vector<int> force;
  int men=0;
  for(auto& r:town.adults){
    auto item=Resource::Sword;
    if(jobAllowed(Job::Archer,w.personSeed(r.id)))
      item=men++<2?Resource::Bow:Resource::WarSpear;
    for(auto g:militaryGoods)r.possessions[g]=item==g;
    force.push_back(r.id);
  }
  check(force.size()==8&&men==4&&w.count(1,Guard)==0,"expected two founding communities");
  const int keep=w.sides[1].base;
  check(!host.request(0,order(FieldOrder::Attack,force,keep)).empty(),"hidden enemy hall targeted");
  auto send=[&](Command c){
    auto error=host.request(0,c);
    check(error.empty(),error.c_str());
  };
  send(transmitted({Verb::Formation,int(Formation::Column)}));
  send(order(FieldOrder::Muster,force));
  send(order(FieldOrder::Move,force,0,w.sides[0].capital+Point{16,0}));
  float walk=0,run=0;
  for(int n=0;n<2*tickRate;++n){
    host.step();
    for(int id:force)walk=std::max(walk,w.objects[id].velocity.sq());
  }
  const Point goal=settings.startingRegions()[1];
  send(order(FieldOrder::Advance,force,0,goal));
  for(int id:force){
    const auto& u=w.objects[id];
    check(u.levy&&u.order.task==Task::AttackMove,"call-up lost on advance");
    check(u.bow()==(u.order.p.x<goal.x-.2f),"militia bows did not deploy behind the front ranks");
  }
  int arrows=0,contacts=0,damage=0,returnHits=0,spears=0,focus=0;
  std::set<int> responders;
  std::vector<int> seen;
  for(int n=0;n<130*tickRate&&!w.finished();++n){
    // A resident can enter shelter between the attacker's decision and
    // the end of this same tick. The next decision must drop that target.
    seen.clear();
    for(int id:w.actors)if(w.objects[id].owner==1&&w.visible(0,w.objects[id]))seen.push_back(id);
    host.step();
    for(int id:force){
      const auto& u=w.objects[id];
      if(!u.active())continue;
      run=std::max(run,u.velocity.sq());
      if(u.enemy&&w.valid(u.enemy)){
        const auto& target=w.objects[u.enemy];
        check(w.enemy(0,target.owner)&&(w.visible(0,target)||std::ranges::find(seen,target.id)!=seen.end()),
              "selected a hidden or friendly enemy");
        if(u.swing==w.tick&&u.spear())++spears;
      }
      returnHits+=u.hurt==w.tick;
    }
    for(auto& shot:w.missiles)if(shot.owner==0&&shot.start==w.tick&&!shot.tower)++arrows;
    for(auto& r:defender.adults){
      const auto& u=w.objects[r.id];
      if(r.post.duty==Duty::Respond&&military(u.kind))responders.insert(u.id);
      if(u.hurt==w.tick)++contacts;
    }
    for(int id:w.structures)if(w.objects[id].owner==1&&w.objects[id].hurt==w.tick)++damage;
    if(!focus&&damage&&w.valid(keep)&&w.visible(0,w.objects[keep])){
      std::vector<int> alive;
      for(int id:force)if(w.valid(id))alive.push_back(id);
      if(!alive.empty()&&!w.finished()){
        send(order(FieldOrder::Attack,alive,keep));
        focus=w.tick;
      }
    }
    if(focus&&w.objects[keep].hurt>focus&&arrows&&spears&&contacts&&!responders.empty()&&returnHits)break;
  }
  std::printf("Founders at tick %d. Arrows %d thrusts %d contacts %d responders %d return hits %d buildings %d focus %d hall hurt %d\n",
      w.tick,arrows,spears,contacts,int(responders.size()),returnHits,damage,focus,w.objects[keep].hurt);
  check(walk>1&&walk<4&&run>9,"militia did not distinguish walking from a combat advance");
  check(arrows&&spears&&contacts&&damage,"mixed group could not reach the enemy town or engage it");
  check(!responders.empty()&&returnHits,"defenders never answered the assault");
  check(focus&&w.objects[keep].hurt>focus,"could not focus the visible enemy hall");
}

// Untouched Frontier stores. Residents collect every grant in person
// before they can be called up. No equipment, money or soldiers are added.
void raid(){
  Settings s;
  s.map=Map::Frontier;
  s.seed=2187;
  World w(s,Community::found);
  Community host(w);
  const auto& town=host.view(0);
  const auto& rival=host.view(1);
  auto send=[&](Command c){
    auto error=host.request(0,transmitted(c));
    check(error.empty(),error.c_str());
  };
  std::vector<int> party;
  std::vector<std::pair<int,Resource>> claims;
  for(auto item:{Resource::Bow,Resource::WarSpear,Resource::Sword}){
    const int count=town.armoury[item];
    for(int i=0;i<count;++i){
      auto found=std::ranges::find_if(town.adults,[&](const Resident& r){
        return std::ranges::find(party,r.id)==party.end()&&
               canEquip(battle::people::bodyFor(w.personSeed(r.id)),item);
      });
      check(found!=town.adults.end(),"missing eligible founders");
      auto& person=*found;
      Command c{Verb::Allocate,int(item),int(Allocation::Grant),{},{person.id,town.families[person.family].house}};
      c.rate=1;
      send(c);
      claims.emplace_back(person.id,item);
      party.push_back(person.id);
    }
  }
  check(claims.size()==20,"unexpected opening stores");
  for(auto& r:town.adults){
    if(party.size()==36)break;
    if(std::ranges::find(party,r.id)==party.end()){
      send(order(FieldOrder::Muster,{r.id}));
      party.push_back(r.id);
    }
  }
  check(party.size()==36,"could not raise the column");
  int ready=0;
  for(int n=0;n<Community::day&&ready<int(claims.size());++n){
    host.step();
    for(auto [id,item]:claims){
      auto* r=town.find(id);
      check(r,"early casualty");
      if(r->directed||r->visit.active())continue;
      check(r->possessions[item]==1,"grant failed before mobilisation");
      send(order(FieldOrder::Muster,{id}));
      check(w.objects[id].arms.weapon==item&&r->possessions[item]==0,"grant duplicated or lost");
      ++ready;
    }
  }
  check(ready==int(claims.size()),"citizens never collected their equipment");
  const int depart=w.tick;
  send(order(FieldOrder::Advance,party,0,s.startingRegions()[1]));
  std::set<int> volunteers,shelter,arrived,fallen;
  int arrows=0,shots=0,hits=0,harm=0,buildingHits=0,firstContact=0;
  std::vector<double> ticks;
  for(int n=0;n<Community::day&&!w.finished();++n){
    using Clock=std::chrono::steady_clock;
    auto before=Clock::now();
    host.step();
    ticks.push_back(std::chrono::duration<double,std::milli>(Clock::now()-before).count());
    for(int id:party){
      const auto& u=w.objects[id];
      if(distance(u.p,w.sides[1].capital)<28)arrived.insert(id);
      if(!u.alive())fallen.insert(id);
      harm+=u.hurt==w.tick;
    }
    for(auto& r:rival.adults){
      const auto& u=w.objects[r.id];
      if(r.post.duty==Duty::Respond&&military(u.kind))volunteers.insert(r.id);
      if(r.post.duty==Duty::Shelter)shelter.insert(r.id);
      hits+=u.hurt==w.tick;
    }
    for(auto& missile:w.missiles)if(missile.start==w.tick){
      if(missile.owner==1)++shots;
      else if(missile.owner==0&&!missile.tower)++arrows;
    }
    for(int id:w.structures)if(w.objects[id].owner==1&&w.objects[id].hurt==w.tick)++buildingHits;
    if(!firstContact&&rival.watch.hostiles)firstContact=w.tick;
  }
  std::ranges::sort(ticks);
  std::printf("Frontier. Departure %d contact %d arrivals %zu of %zu fallen %zu. Attacker arrows %d. "
              "Responders %zu sheltered %zu return shots %d. Hits taken %d dealt %d buildings %d. "
              "Host %zu ticks median %.3f ms p95 %.3f ms p99 %.3f ms max %.3f ms.\n",
              depart,firstContact,arrived.size(),party.size(),fallen.size(),arrows,volunteers.size(),shelter.size(),
              shots,harm,hits,buildingHits,ticks.size(),ticks[ticks.size()/2],ticks[ticks.size()*95/100],
              ticks[ticks.size()*99/100],ticks.back());
  check(firstContact>depart&&arrows&&hits+buildingHits,"militia failed to reach or fight the opposing town");
  check(!volunteers.empty()&&shots&&harm,"town did not respond to a militia assault");
}
}
int main(int argc,char** argv){
  if(argc==2&&std::string_view(argv[1])=="--raid"){raid();return 0;}
  privateWeapon(Resource::Sword,Guard);
  privateWeapon(Resource::WarSpear,Spear);
  privateWeapon(Resource::Bow,Bowman);
  for(auto role:{FieldRole::Brawler,FieldRole::Club,FieldRole::Thrower}){
    improvisedFight(role,false);
    improvisedFight(role,true);
  }
  isolatedStone();
  for(auto state:{Response::Idle,Response::Walking,Response::Held,Response::Directed,Response::Fleeing})
    selfDefence(state);
  rearRank(false);
  rearRank(true);
  lostSight();
  answerThreat(true);
  answerThreat(false);
  ramAtGate();
  founders();
  for(Verb verb:{Verb::Release,Verb::Assign,Verb::TimeOff}){
    legacyService(verb);
    yardReturn(verb);
  }
  yardReturn(Verb::Release,true);
  for(auto v:{Verb::Release,Verb::Assign,Verb::TimeOff,Verb::Go,Verb::AttackMove,Verb::Patrol,Verb::Stop})
    recallVolunteer(v);
  for(auto field:{FieldOrder::Move,FieldOrder::Release,FieldOrder::Advance})
    recallVolunteer(Verb::FieldOrder,field);
  cartLoan(false);
  cartLoan(true);
  assault();
}
