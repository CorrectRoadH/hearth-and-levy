#include "community.hpp"
#include "rts/hydrology.hpp"
#include "layout.hpp"
#include "perimeter.hpp"

namespace battle::rts {
using enum Kind;
namespace {
bool wants(const TownView& t,Job j){
  return t.bonus[int(j)]||std::ranges::any_of(t.adults,[j](const Resident& r){return r.choice==j;});
}
bool clothingOrder(const TownView& t){
  if(t.market.goal[Resource::Wool]||t.market.goal[Resource::Cloth])return true;
  for(auto j:{Job::Shepherd,Job::Weave,Job::Tan,Job::Tailor})if(t.bonus[int(j)])return true;
  return std::ranges::any_of(t.adults,[](const Resident& r){
    return textileJob(r.choice)||r.preferenceOrder.active();
  });
}
bool alarm(const TownView& t){
  return std::ranges::any_of(t.families,[](const Family& f){return f.memory>25;});
}
}
Kind Community::nextProject(int player,const TownView& t)const{
  if(!t.plans.empty())return t.plans.front().kind;
  auto has=[&](Kind kind){return w.count(player,kind,false)>0;};
  // A border raid can keep a single outbuilding under constant fire.
  // The training yard makes imported weapons useful before a smith arrives.
  if(alarm(t)&&has(Market)&&!has(Barracks))return Barracks;
  const bool homeless=w.count(player,House,false)+w.count(player,Hall,false)+w.count(player,Manor,false)<int(t.families.size());
  int mouths=int(t.adults.size());
  for(auto& f:t.families)mouths+=int(f.children.size());
  // A planted field takes a full growing season before its first yield.
  // Plan the next one ahead of population growth rather than waiting for famine.
  const int farms=w.count(player,Farm,false);
  // A household eats four times a day. Mature towns need enough land to
  // cover cooks' recipes, planting seed, and time spent hauling the harvest.
  // A stronger rival sows further ahead.
  const auto& seat=w.config.slots[player];
  const auto plan=ambition(seat.seat);
  const bool ambitious=seat.bot()&&w.config.map!=Map::Frontier;
  const int sown=ambitious?plan.mouths:12;
  int fields=std::max(1,(mouths+sown-1)/sown);
  const auto& stock=w.sides[player].stock;
  // Start one meal earlier if the next farm would cut into kitchen fuel.
  // Cooking with stalks draws more grain from the same fields.
  const bool lowFuel=stock[1]<spec(Farm).cost[1]+(mouths+6)/7;
  if(mouths>24&&stock[0]<mouths*(lowFuel?3:2)){
    const int fed=sown*3/4;
    fields=std::max(fields,(mouths+fed-1)/fed);
    // A growing town can otherwise spend every last log on housing
    // while existing plots fall further behind the number of mouths.
    if(farms<fields&&has(Market))return Farm;
  }
  // A requested watch can train with imported equipment. After the
  // founding families have a roof, food and somewhere to trade, reserve
  // the first yard before discretionary expansion or a whole ore chain.
  if(farms&&has(Market)&&(!homeless||w.count(player,House,false)>=4)){
    const bool guards=t.watch.guards||wants(t,Job::Watch)||t.leader.defenceOrder();
    const bool archers=t.watch.archers||wants(t,Job::Archer)||t.leader.defenceOrder();
    // A brief dip in the pantry should not spend the savings for an
    // ordered yard on a different building. More acreage still comes
    // first when the existing farms cannot feed the growing town.
    if((guards||archers)&&stock[0]<mouths&&farms<fields)return Farm;
    const bool yard=guards&&!has(Barracks);
    if(yard&&stock[2]>=spec(Barracks).cost[2])return Barracks;
    if(archers&&!has(Range))return Range;
    if(yard&&!homeless&&farms>=fields)return Barracks;
  }
  // A council bent on war cannot wait until the last new couple has a
  // house. Its smithy comes first as long as the older fields feed everyone.
  if(ambitious&&w.tick>=(plan.raids-Ambition::drills)*day&&has(Barracks)&&
     farms>=(mouths+11)/12&&stock[0]>=mouths/2){
    if(!has(Depot))return Depot;
    if(!has(Forge))return Forge;
    if(!has(Armoury)&&mouths>=16&&besieging(player))return Armoury;
  }
  if(homeless)return House;
  if(!has(Market))return Market;
  if(farms<fields)return Farm;
  // A busy outer ward needs a nearby stall. Protect fuel for the
  // kitchens before commissioning a discretionary second market.
  int wards=1+(mouths-1)/20;
  if(w.count(player,Market,false)<wards&&stock[0]>=mouths)return Market;
  if(w.config.map==Map::Estuary&&!has(Wharf)&&
     (wants(t,Job::Fish)||(stock[0]<2*mouths&&stock[1]>=spec(Wharf).cost[1]+Skiff::timber+6))&&
     wharfSite(w,player,w.sides[player].capital,55.f))return Wharf;
  bool bows=t.watch.archers||alarm(t)||wants(t,Job::Archer)||t.leader.defenceOrder();
  const bool armedGoal=t.leader.active()&&t.leader.current==TownGoal::Defence;
  bool defense=armedGoal||t.watch.guards||alarm(t)||wants(t,Job::Watch)||bows||w.config.slots[player].delegated()||t.war.mobilising();
  if(!has(Depot)&&(defense||t.market.office.atHome(TradePolicy::Defence)||wants(t,Job::Ore)||wants(t,Job::Smith)||
      t.market.goal[Resource::Ore]>16||t.market.goal[Resource::Sword]>2))return Depot;
  if(has(Depot)&&!has(Forge))return Forge;
  if(has(Forge)&&bows&&!has(Range))return Range;
  if(has(Forge)&&!has(Barracks))return Barracks;
  if(has(Barracks)&&!has(Armoury)&&defense&&stock[0]>=2*mouths&&mouths>=16)return Armoury;
  if(has(Barracks)&&!has(Range)&&(w.config.slots[player].delegated()||t.war.mobilising()))return Range;
  if(clothingOrder(t)||(w.tick>=day&&std::ranges::any_of(t.textiles.demand,[](int n){return n>0;}))){
    if(!has(Pasture))return Pasture;
    if(!has(Weaver))return Weaver;
    if(!has(Tannery)&&(wants(t,Job::Tan)||t.textiles.materials[Resource::Leather]))return Tannery;
    if(!has(Tailor))return Tailor;
  }
  return Count;
}
// Hold the cost of a single field while food is running low. The logs
// stay in public stock until a foundation is actually placed. A council
// order always takes precedence over an automatically planned field.
int Community::fieldReserve(int player,const TownView& t)const{
  if(t.plans.empty()){
    int mouths=int(t.adults.size());
    for(const auto& f:t.families)mouths+=int(f.children.size());
    if(mouths<=24||w.sides[player].stock[0]>=3*mouths)return 0;
  }
  return nextProject(player,t)==Farm?spec(Farm).cost[1]:0;
}
int Community::plannedSite(int player,TownView& t,Kind demand){
  bool afraid=alarm(t);
  bool danger=t.watch.alert(w.tick);
  auto& side=w.sides[player];
  const auto& line=outworks[player];
  bool urgent=afraid&&(demand==Barracks||demand==Range||demand==Forge||demand==Depot);
  int best=0,site=0;
  for(int id:w.structures){
    auto& b=w.objects[id];
    if(b.owner!=player||!b.alive())continue;
    bool repair=b.complete();
    if(repair&&(b.hp>=b.maxHp||!side.stock[b.kind==Wall?2:1]))continue;
    if(repair&&b.kind!=Town&&urgent)continue;
    if(repair&&b.kind!=Town&&afraid&&w.tick-side.warning<tickRate*10&&distance(b.p,side.alarm)<5)continue;
    int rank=repair?(b.kind==Town?52:12):b.kind==Town?100:
      afraid&&(b.kind==Tower||b.kind==Barracks)?60:residence(b.kind)?40:line.includes(id)?19:
      b.kind==Depot?24+5*t.bonus[int(Job::Ore)]:25;
    if(rank>best){best=rank;site=id;}
  }
  if(!urgent&&t.plans.empty()&&w.tick%(4*tickRate)==0){
    // A large town can keep its civic crew in place while another
    // carpenter takes a paid watch contract. Repeated field additions
    // must not require a perfectly idle council meeting between them.
    const bool campaign=t.leader.defenceOrder()&&line.entrance&&w.tick>=day;
    const bool parallel=site&&t.adults.size()>=24&&(campaign||side.stock[0]>=2*int(t.adults.size()))&&
      (line.entrance||w.config.slots[player].raiders()||t.leader.defenceOrder())&&
      (w.objects[site].kind==Farm||residence(w.objects[site].kind));
    if(!site||parallel){
      int bill=raiseDefences(player,t,demand);
      if(!site)site=bill;
    }
  }
  if(demand==Count||!side.canPay(spec(demand).cost))return site;
  // Keep paid foundations on the ledger, but a funded player plan,
  // food shortage or an urgent military order can take the next shift.
  if(site&&!line.includes(site))return site;
  if(site&&t.plans.empty()&&!urgent&&demand!=Farm&&!residence(demand)){
    // A town with a spare crew may start an ordered workshop during
    // routine wall expansion. Keep the watch and next meal protected.
    const bool clothing=demand==Pasture||demand==Weaver||demand==Tannery||demand==Tailor;
    // A computer town that arms itself cannot wait for the last palisade.
    const bool arms=w.config.slots[player].bot()&&(demand==Depot||demand==Forge||demand==Barracks||demand==Range||demand==Armoury);
    if(danger||t.war.threatened()||t.adults.size()<12||
       (!arms&&(!clothing||side.stock[0]<side.population||!clothingOrder(t))))return site;
  }
  // A council-approved plan may spend the reserve. An automatic project
  // should not leave the kitchens without fuel for their next round.
  if(t.plans.empty()&&!urgent&&demand!=Farm&&spec(demand).cost[1]){
    int reserve=side.stock[0]<side.population?(side.population+6)/7:0;
    // Only unmade bows still need timber. Existing bows are already paid for.
    if(t.watch.archers&&w.count(player,Range,false)&&w.count(player,Forge,false))
      reserve+=t.watchReport(w,player).bowReserve(t.watch.archers,t.armoury[Resource::Bow]);
    if(side.stock[1]-spec(demand).cost[1]<reserve)return site;
  }
  if(!t.plans.empty()){
    auto& plan=t.plans.front();
    int id=fortification(demand)?wallSection(player,plan,0):project(player,demand,plan.site);
    if(id){
      if(plan.sections>1){plan.site=plan.at(1);--plan.sections;}
      else t.plans.erase(t.plans.begin());
    }else if(plan.sections>1&&barrier(demand)){
      // A cart on the first bay need not stall the opposite end.
      id=wallSection(player,plan,plan.sections-1);
      if(id)--plan.sections;
    }
    return id?id:site;
  }
  if((w.tick/tickRate)%4)return site;
  int previous=site;
  site=0;
  Point centre=side.capital;
  if(demand==Wharf){
    if(auto bank=wharfSite(w,player,centre,55.f))return project(player,Wharf,*bank);
    return previous;
  }
  if(demand==Depot){
    int ore=w.deposit(player,Ore,centre);
    if(!ore)return previous;
    centre=w.objects[ore].p;
  }
  // Once the first ring fills, search the visible outskirts as well.
  // Rotate the samples each cycle so a narrow site between roads can be used.
  Point fallback{};
  int leastDamage=int(coppice.size())+1;
  for(const auto& plot:plots(w,player,demand,centre,t.leader)){
    auto where=plot.p;
    if(danger&&demand!=Depot){
      // Give builders space behind the town. The damaged building marks
      // where a shot landed, not necessarily where the attackers are.
      if(distance(where,t.watch.lastSeen)<18.f+spec(demand).radius)continue;
      if(plot.generous&&dot(where-centre,t.watch.lastSeen-centre)>0)continue;
    }
    if(!districtAllowed(w,player,demand,where))continue;
    if(!w.canPlace(player,demand,where,plot.generous))continue;
    // A longer walk to a new field can save several seasons of wood.
    // Keep the least destructive legal plot as a fallback if every
    // candidate covers a visible stump. Player plans have first choice.
    int damage=0;
    for(const auto& root:coppice){
      const auto& tree=w.objects[root.tree];
      if(Stool::overlaps(tree,where,spec(demand).radius)&&w.sight[player].at(tree.p)==2)
        ++damage;
    }
    if(!damage)site=project(player,demand,where);
    else if(damage<leastDamage&&suitable(player,demand,where)){
      fallback=where;
      leastDamage=damage;
    }
    if(site)break;
  }
  // The outer plot search rotates. When woodland surrounds the last
  // clearing the tree that was cut there may be its only legal centre.
  // Try surveyed stumps before giving up, after all non-destructive sites.
  if(!site&&leastDamage>int(coppice.size())){
    for(const auto& root:coppice){
      const auto& tree=w.objects[root.tree];
      if(w.sight[player].at(tree.p)!=2||distance(tree.p,centre)>(demand==Depot?9.f:34.f)||
         (danger&&demand!=Depot&&distance(tree.p,t.watch.lastSeen)<18.f+spec(demand).radius)||
         !districtAllowed(w,player,demand,tree.p)||!suitable(player,demand,tree.p))continue;
      int damage=0;
      for(const auto& neighbour:coppice)
        if(Stool::overlaps(w.objects[neighbour.tree],tree.p,spec(demand).radius))++damage;
      if(damage<leastDamage){
        leastDamage=damage;
        fallback=tree.p;
      }
      if(leastDamage==1)break;
    }
  }
  if(!site&&leastDamage<=int(coppice.size()))site=project(player,demand,fallback);
  return site?site:previous;
}

void Community::schedule(int player,TownView& t){
  auto& side=w.sides[player];
  const int camp=side.base;
  const bool settled=w.valid(camp)&&w.objects[camp].complete();
  auto site=[&](Kind k){return w.nearest(player,side.capital,k);};
  int pasture=0;
  for(auto& animal:w.sheep)if(animal.owner==player&&w.valid(animal.pen)&&animal.yard==Sheep::Yard::Graze&&
        animal.fleece==100&&!animal.shearer&&
        distance(animal.p,w.objects[animal.pen].p)<w.objects[animal.pen].radius()){
    pasture=animal.pen;break;
  }
  const int loom=site(Weaver),tannery=site(Tannery),tailor=site(Tailor);
  const int market=site(Market),forge=site(Forge),barracks=site(Barracks),range=site(Range);
  int mine=site(Depot),seam=mine?w.deposit(player,Ore,w.objects[mine].p):0;
  if(seam&&distance(w.objects[seam].p,w.objects[mine].p)>9)seam=0;
  int mouths=std::max(side.population,int(t.adults.size()));
  for(const auto& f:t.families)mouths+=int(f.children.size());
  const bool foodShort=side.stock[0]<mouths;
  // At two mealtimes' notice a large town can still sow, reap, carry
  // and cook. One mealtime is shorter than many farm round trips.
  // Reserve the actual shortage signal for non-food work and alerts.
  const bool largeTown=mouths>=28;
  const bool prepareMeals=foodShort||(largeTown&&side.stock[0]<2*mouths);
  const int kitchens=std::clamp((mouths+12)/13,2,foodShort?garrisonLimit(Town):7);
  // Replant idle plots in parallel when stores cannot cover the next meal.
  const int sowers=foodShort?std::clamp((mouths+31)/32,3,7):3;
  struct Harvest {int id,unclaimed;};
  std::vector<Harvest> ripe;
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner==player&&b.kind==Farm&&b.alive()&&b.amount>0&&b.complete())
      ripe.push_back({id,b.amount});
  }
  // A delivery already carried off the field has been subtracted from
  // its yield. Reserve only the uncut part of each working shift.
  auto reserveCrop=[&](const Resident& r){
    const auto& a=r.agreement;
    if(r.job!=Job::Food||!a.publicWork()||a.stage!=Delivery::Work||!crop(a.good))return;
    auto plot=std::ranges::lower_bound(ripe,r.workplace,{},&Harvest::id);
    if(plot!=ripe.end()&&plot->id==r.workplace)
      plot->unclaimed-=std::max(0,a.quota-w.objects[r.id].load);
  };
  for(const auto& r:t.adults)reserveCrop(r);
  const int harvesters=std::min(2*int(ripe.size()),prepareMeals?std::clamp((mouths+5)/6,8,24):8);
  int grain=0;
  for(auto g:crops)grain+=t.granary[g];
  // Grain is an ingredient. A queue for cooked meals alone should not
  // keep fields working once six meals per person are waiting to be
  // cooked. Protect explicit reserves and orders for a particular crop.
  const int mealsToStore=std::max(0,t.market.goal[Resource::Food]-side.stock[0]);
  const bool fulfilled=!t.market.wanted[Resource::Food]&&
      std::ranges::none_of(crops,[&](Resource g){return t.market.wanted[g]>0;});
  const bool surplus=grain>6*mouths+18+mealsToStore&&
      std::ranges::none_of(crops,[&](Resource g){
        int keep=t.market.goal[g];
        const auto& order=t.market.request;
        if(!order.buy&&order.good==g)keep=std::max(keep,order.quantity);
        return t.granary[g]>0&&t.granary[g]<keep;
      });
  const bool fullGranary=(fulfilled&&grain>3*mouths+18)||surplus;
  int food=w.deposit(player,Berries,side.capital);
  int field=0;
  auto emptyPlot=[&]{
    int idle=0;
    for(int id:w.structures){
      auto& b=w.objects[id];
      if(b.owner!=player||b.kind!=Farm||!b.alive()||!b.complete()||seedFor(t,b.field)==Resource::Count)continue;
      if(!fullGranary||b.field.plan!=Resource::Count)return id;
      if(!idle)idle=id;
    }
    return idle;
  };
  field=emptyPlot();
  int timber=w.deposit(player,Tree,side.capital),stone=w.deposit(player,Rock,side.capital);
  const Kind priority=nextProject(player,t);
  // A builder cannot fund a site until someone can see it. A paid survey
  // walks back into sight, then leaves the usual placement checks intact.
  // Settle before consuming the plan, so a cancelled plan cannot pay out.
  if(w.config.fog)for(auto& r:t.adults){
    if(r.job!=Job::Explore||!r.agreement.publicWork())continue;
    auto& u=w.objects[r.id];
    const bool current=!t.plans.empty()&&u.order.p==t.plans.front().site;
    const bool reached=current&&w.sight[player].at(u.order.p)==2&&distance(u.p,u.order.p)<=13.5f;
    if(reached)t.log(w.tick,r,Entry::Scouted,Resource::Food,0);
    if(reached||!current||w.tick>=r.agreement.due||t.watch.alert(w.tick)||
       u.order.task!=Task::Move||u.enemy)settle(r,u,reached);
  }
  const int projectId=plannedSite(player,t,priority);
  bool survey=settled&&!projectId&&!t.plans.empty()&&w.sight[player].at(t.plans.front().site)==1&&
              side.canPay(spec(priority).cost)&&!t.watch.alert(w.tick)&&!t.war.threatened()&&
              hour(w.tick)>=6&&hour(w.tick)<17&&
              std::ranges::none_of(t.adults,[](const Resident& r){
                return r.job==Job::Explore&&r.agreement.publicWork();
              });
  if(projectId)prices(player,t,nextProject(player,t));
  // Don't send every worker on a wall contract to the same pair of
  // stakes. Prefer the nearest unfinished bay without a builder.
  const bool frontage=projectId&&fortification(w.objects[projectId].kind)&&!w.objects[projectId].complete();
  const auto& line=outworks[player];
  // Where two carpenters are already covering the farm or house, one
  // more can finish a paid gate and its wings between civic projects.
  const bool worksOrder=t.leader.defenceOrder()&&w.valid(line.entrance)&&w.tick>=day;
  const bool support=projectId&&(!foodShort||worksOrder)&&t.plans.empty()&&w.valid(line.entrance)&&
    t.adults.size()>=24&&(w.objects[projectId].kind==Farm||residence(w.objects[projectId].kind));
  std::vector<std::pair<int,int>> bays;
  int civicCrew=0,wallCrew=0;
  if(frontage||support){
    const bool automatic=support||line.includes(projectId);
    for(int id:w.structures){
      const auto& b=w.objects[id];
      if(b.owner==player&&(fortification(b.kind)||(support&&b.kind==Tower))&&
         b.alive()&&!b.complete()&&line.includes(id)==automatic)
        bays.emplace_back(id,0);
    }
    for(const auto& r:t.adults)if(r.job==Job::Build&&r.agreement.active()){
      if(r.workplace==projectId)++civicCrew;
      for(auto& [id,n]:bays)if(id==r.workplace){++n;++wallCrew;}
    }
  }
  auto buildingSite=[&](const Object& u){
    int best=projectId;
    float score=1.e6f;
    for(auto [id,n]:bays){
      auto& b=w.objects[id];
      float d=distance(u.p,b.p)+n*32.f-(b.kind==Gate?1.f:b.kind==Tower?4.f:0.f);
      if(d<score){score=d;best=id;}
    }
    return best;
  };
  const int fieldTimber=fieldReserve(player,t);
  const bool afraid=alarm(t);
  ambitions[player].refresh(w,t,player,!settled||afraid||foodShort||frontage);
  personalTime[player].refresh(w,t,player,!settled||afraid||foodShort||frontage);
  const auto strength=t.watchReport(w,player);
  const int guards=strength.guards.serving,archers=strength.archers.serving;
  const int recruits=strength.guards.target,bowmen=strength.archers.target;
  const bool militia=t.emergencyDrill(w,player);
  // A farm can wait for reinforcements during an attack or when the
  // garrison falls below a quarter of the requested watch.
  const bool defend=t.watch.alert(w.tick)||t.war.threatened()||
                    strength.soldiers()<std::max(2,(recruits+bowmen)/4);
  // A proposed expansion must not tie up every log in a well-fed town.
  // If the current acreage already covers its population, a directed
  // muster may draw on the expansion reserve after funding kitchen fuel.
  // Leave all explicitly queued sites and the first fields protected.
  const bool muster=fieldTimber&&t.plans.empty()&&
      (guards<t.watch.guards||archers<t.watch.archers)&&
      w.count(player,Farm)*14>=mouths;
  const auto& m=t.market;
  const bool shelter=projectId&&!w.objects[projectId].complete()&&residence(w.objects[projectId].kind)&&
                     std::ranges::any_of(t.families,[](const Family& f){return !f.house;});
  std::array<int,int(Job::Count)> assigned{};
  HarvestClaims claims(w.objects.size());
  for(const auto& r:t.adults){
    claims.record(r,w.objects[r.id]);
    if(r.agreement.publicWork())++assigned[int(r.job)];
  }
  // A volunteer can make a missing bow, but cannot take the last one
  // promised to a named archer who has yet to report for training.
  auto waitingBows=std::ranges::count_if(t.adults,[](const Resident& a){
    return (a.choice==Job::Archer||a.fieldRole==FieldRole::Archer)&&
        a.equipped.pieces.weapon!=Resource::Bow&&!a.agreement.training()&&!a.possessions[Resource::Bow];
  });
  auto makingBows=std::ranges::count_if(t.adults,[](const Resident& a){
    return a.job==Job::Smith&&a.agreement.active()&&a.agreement.good==Resource::Bow;
  });
  // An open berth goes to a named fisher before ordinary volunteers.
  // Both passes use the same shift, contract and safety checks. If the
  // appointee is asleep or busy the next eligible worker can still sail.
  const bool fishFirst=settled&&!w.boats.empty()&&landing(player,side.capital)&&
      std::ranges::any_of(t.adults,[](const Resident& r){return r.choice==Job::Fish;});
  for(int pass=fishFirst?0:1;pass<2;++pass)for(auto& r:t.adults){
    if(fishFirst&&((pass==0)!=(r.choice==Job::Fish)))continue;
    Object& u=w.objects[r.id];
    auto& family=t.families[r.family];
    if((r.id==t.hero.resident&&!r.agreement.active()&&!r.visit.active())||u.controlled()||u.afloat||u.countering()||r.directed||r.post.duty==Duty::Shelter||r.post.duty==Duty::Expedition||r.manualUntil>w.tick||(!r.agreement.active()&&r.visit.active()))continue;
    if(r.manualUntil&&r.post.duty==Duty::Field&&
       (u.inside||u.order.task!=Task::Idle||u.enemy))continue;
    if(r.manualUntil){
      r.post={};
      r.manualUntil=0;
      if(!r.agreement.active()){leave(u);w.issue(u,{});}
    }
    bool free=r.freeUntil>w.tick;
    if(!free){r.preference=Job::Auto;r.freeUntil=0;}
    if(military(u.kind)){
      const bool unpaid=r.unpaidSince&&w.tick-r.unpaidSince>=day&&!t.famine();
      const bool surplusWatch=w.tick%day==0&&w.tick-r.since>=day&&
                         w.count(player,u.kind)>(u.kind==Bowman?bowmen:recruits);
      if(!u.enemy&&!t.watch.alert(w.tick)&&r.choice==Job::Auto&&(unpaid||surplusWatch)){
        if(!r.equipped.borrowed)demobilise(r,u);
        else if(int yard=dischargeSite(u)){
          r.fieldRole=FieldRole::None;
          beginDischarge(r,u,yard);
        }
      }
      continue;
    }
    int hourNow=hour(w.tick+int(hash(r.id)%7)*tickRate);
    auto& a=r.agreement;
    const bool volunteer=militia&&!assigned[int(Job::Watch)]&&
        (r.choice==Job::Auto||r.choice==Job::Watch)&&r.id!=m.office.resident&&
        canTrain(t,r,Job::Watch)&&jobAllowed(Job::Watch,w.personSeed(r.id));
    // Sound the call at night too. A funded drill already in progress
    // can finish even if the attackers withdraw partway through.
    bool night=(hourNow>=21||hourNow<6)&&family.house&&!free&&!volunteer&&
               !(a.training()&&(t.watch.alert(w.tick)||r.workplace==camp));
    // Finish paid food work through the afternoon. A nearby worker can
    // cook the evening batch without starting a new cross-town journey.
    // The usual night, alarms and explicit orders still take precedence.
    const bool kitchen=prepareMeals&&largeTown&&!afraid&&distance(u.p,side.capital)<10.f;
    const bool essential=kitchen||(largeTown&&prepareMeals&&a.active()&&
        (r.job==Job::Cook||r.job==Job::Sow||(r.job==Job::Food&&crop(a.good))));
    if(!essential&&!night&&family.house&&!free&&!volunteer&&!a.training()&&r.choice==Job::Auto&&!afraid&&hourNow>=16){
      float walk=distance(u.p,w.objects[family.house].p);
      if(!r.agreement.active()||walk>float(95-w.tick%day/tickRate))night=true;
    }
    if(a.active()){
      if(a.stage==Delivery::Returning){
        if(u.inside&&r.deliverySince>=0)continue;
        if(u.inside)leave(u);
        if(u.order.task!=Task::Deposit||!w.valid(u.order.target))returnLoad(r,u);
        continue;
      }
      if(r.job==Job::Explore){
        if(a.publicWork()||scouts[player].assigned(r.id,r.agreement.ticket))continue;
        if(!night&&!afraid&&u.order.task==Task::Move&&w.tick<a.due)continue;
        bool arrived=u.order.task==Task::Idle;
        if(arrived)t.log(w.tick,r,Entry::Scouted,Resource::Food,0);
        settle(r,u,arrived);
        if(!night&&!afraid&&outing(r,u,false,claims))continue;
      }else{
        bool working=u.inside?u.inside==r.workplace:
          (u.order.target==r.workplace&&u.order.task!=Task::Idle);
        if(working&&w.valid(r.workplace)&&w.tick<a.due&&(!night||r.job==Job::Trade))continue;
        if(a.publicWork())--assigned[int(r.job)];
        claims.record(r,u,-1);
        if(u.inside&&u.load)leave(u);
        cancel(r,u);
        if(a.active())continue;
      }
    }
    if(r.visit.active())continue;
    if(night){
      if(u.inside!=family.house){
        leave(u);
        if(u.order.task!=Task::Garrison||u.order.target!=family.house)
          w.issue(u,{Task::Garrison,family.house,w.objects[family.house].p});
      }
      continue;
    }
    if(u.inside)leave(u);
    if(u.enemy)continue;
    if(survey&&!free&&r.choice==Job::Auto&&r.id!=m.office.resident&&!r.fitting&&
       !r.trip.active()&&r.post.duty==Duty::None&&u.active()&&!u.load&&r.id!=t.control.resident){
      const auto pay=t.shiftPay(r,Job::Explore,side.stock[3],side.stock[0]);
      const auto& bill=spec(priority).cost;
      if(pay.funded()&&side.stock[3]>=bill[3]+pay.coins&&side.stock[0]>=bill[0]+pay.meals&&
         accept(r,u,Job::Explore,0)){
        survey=false;
        w.issue(u,{Task::Move,0,t.plans.front().site});
        continue;
      }
    }
    // An appointed trader has first call on funded trips. Between orders
    // they still work, eat, rest and shop under the ordinary household rules.
    const bool officer=m.office.resident==r.id;
    if(officer&&market&&!free&&!assigned[int(Job::Trade)]&&shipment(player,t,r).quantity&&
       accept(r,u,Job::Trade,market)){
      if(!callForWork(r,u))continue;
      ++assigned[int(Job::Trade)];
      continue;
    }
    // Stagger leisure. Families that have recently lived through a raid
    // favour a short forage near home and a turn on the watch.
    int shift=((w.tick%day)*8/day+hash(r.id)%4)%4;
    const bool bowyer=range&&t.armoury[Resource::Bow]+makingBows<std::max(int(waitingBows),
        t.watch.archers-archers)&&side.stock[1]>=bowTimber&&
        (r.choice==Job::Archer||r.choice==Job::Auto||r.choice==Job::Smith);
    bool opening=volunteer||bowyer||(jobAllowed(Job::Watch,w.personSeed(r.id))&&
        ((barracks&&guards<t.watch.guards&&canTrain(t,r,Job::Watch))||
         (range&&archers<t.watch.archers&&canTrain(t,r,Job::Archer))));
    // A household alienated by levies or coercion prioritises another
    // personal outing. Existing contracts, a defence emergency and the
    // player's explicit orders still take precedence.
    bool protest=t.leader.resident&&family.civic.unhappy()&&!family.civic.duty&&shift==1;
    bool leisure=!family.civic.duty&&r.choice==Job::Auto&&settled&&family.house&&!afraid&&!opening&&(shift==0||protest)&&
                 w.tick-r.lastOuting>=day/2&&hourNow<15&&(protest||!projectId||assigned[int(Job::Build)]>0);
    bool hungry=family.hunger&&family.pantry<2&&family.coins<t.foodPrice*2;
    if(!free&&!hungry&&!opening&&(!projectId||assigned[int(Job::Build)])&&personalTurn(t,r,u,claims))continue;
    if(free||leisure||(hungry&&!volunteer&&r.choice==Job::Auto)){
      if(!hungry&&r.preference==Job::Auto&&commission(r,u,claims))continue;
      if(outing(r,u,true,claims)||free)continue;
    }
    Job job=Job::Auto;
    int target=0,score=-10000;
    auto bid=[&](Job j,int workplace,int value,int limit){
      if(!jobAllowed(j,w.personSeed(r.id))||!w.valid(workplace)||(r.choice!=Job::Auto&&r.choice!=j))return;
      int count=assigned[int(j)];
      if(count>=limit&&r.choice==Job::Auto)return;
      int weight=value+int(hash(r.id*41+int(j))%10)+7*t.bonus[int(j)]+4*r.skills.level(j)-count*7;
      if(r.choice==Job::Auto)weight+=influence(r,u,j,workplace);
      if(!opening&&r.choice==Job::Auto&&(!projectId||assigned[int(Job::Build)]))
        weight+=ambitions[player].influence(w,t,r,u,j,workplace);
      if(weight>score){score=weight;target=workplace;job=j;}
    };
    bool emergency=projectId&&afraid&&w.objects[projectId].kind==Barracks&&!w.objects[projectId].complete();
    // A paid foundation in a small settlement needs a lead carpenter.
    // Once staffed, the next volunteer weighs the rest of town's needs.
    const int builders=assigned[int(Job::Build)];
    const bool lead=projectId&&!w.objects[projectId].complete()&&!foodShort&&
                    (mouths<=24||frontage||w.objects[projectId].kind==Tower);
    const bool assist=support&&civicCrew>=2&&!wallCrew&&!bays.empty();
    int priorityBuild=lead?(builders?87:106):assist?92:72;
    // Complete a paid roof for a waiting household even during a short
    // dip in public food. Workers still bid for kitchen and harvest shifts.
    if(shelter&&builders<2)priorityBuild=builders?95:106;
    bid(Job::Build,frontage||assist?buildingSite(u):projectId,projectId==camp?156:emergency?134:priorityBuild,
        projectId==camp?8:frontage?std::clamp(int(bays.size()),2,6):3);
    if(settled){
      auto gatherBid=[&](Job j,int& source,Resource good,int weight,int max){
        int demand=m.wanted[good];
        if(!demand&&!t.bonus[int(j)]&&r.choice!=j)return;
        if(!demand&&r.choice==Job::Auto&&t.balance(side,good)>2*m.goal[good]+50)return;
        if(demand<=14*(assigned[int(j)])&&!t.bonus[int(j)]&&r.choice!=j&&demand<20)return;
        if(source&&!claims.available(w.objects[source])){
          Point centre=j==Job::Ore?w.objects[mine].p:side.capital;
          source=wildSource(player,centre,j,0,&claims);
          if(source&&j==Job::Ore&&distance(w.objects[source].p,centre)>9)source=0;
        }
        // A distant expedition should not take the final meal in wages.
        if(source&&r.choice==Job::Auto&&j!=Job::Food&&side.stock[0]==1&&
           distance(w.objects[source].p,side.capital)>33.f&&t.shiftPay(r,j,side.stock[3],1).meals)return;
        bool shortfall=!projectId&&priority!=Count&&good<=Resource::Stone&&
            side.stock[int(good)]<spec(priority).cost[int(good)];
        if(shortfall)weight+=26;
        bid(j,source,weight+std::min(28,demand/2)+m.price[good]*2,max);
      };
      if(!w.boats.empty()&&(r.choice==Job::Fish||t.granary[Resource::Fish]<16||foodShort))
        bid(Job::Fish,landing(player,u.p),foodShort?119:92,Skiff::perTown);
      if(field&&(!fullGranary||r.choice==Job::Sow||w.objects[field].field.plan!=Resource::Count))
        bid(Job::Sow,field,87,sowers);
      const bool fuel=side.stock[1]>fieldTimber||(side.stock[1]&&side.stock[0]<cropInfo(Resource::Wheat).meals);
      if(cookFrom(t,fuel)!=Resource::Count&&(m.wanted[Resource::Food]||r.choice==Job::Cook||side.stock[0]<72))
        bid(Job::Cook,camp,kitchen?133:family.hunger?116:foodShort?105:92,kitchens);
      if(harvesters){
        int id=0;
        float best=1e6f;
        for(const auto& plot:ripe)if(plot.unclaimed>0){
          float cost=distance(u.p,w.objects[plot.id].p)+(plot.unclaimed<7?8.f:0.f);
          if(cost<best){best=cost;id=plot.id;}
        }
        // Separate fields need simultaneous crews. Diminishing returns
        // for the seventh reaper are smaller than for seven on one row.
        int crews=std::max(0,assigned[int(Job::Food)]-6);
        bid(Job::Food,id,prepareMeals?106+4*crews:84,harvesters);
      }
      gatherBid(Job::Food,food,Resource::Food,family.hunger?90:56,3);
      // A large garrison cannot keep pace with both housing and a
      // palisade on the village's four woodcutters. Offer paid shifts
      // while the market still needs logs for the next surveyed stretch.
      const bool mobilised=worksOrder&&mouths>=48&&m.wanted[Resource::Wood]>20;
      const int teams=std::max(0,assigned[int(Job::Timber)]-3);
      gatherBid(Job::Timber,timber,Resource::Wood,mobilised?68+5*teams:55,
                mobilised?4+std::min(10,mouths/10):4);
      gatherBid(Job::Stone,stone,Resource::Stone,42,2);
      gatherBid(Job::Ore,seam,Resource::Ore,45,2);
      const int timberLeft=side.stock[1]-(r.choice==Job::Auto?fieldTimber:0);
      const int armsTimber=defend?side.stock[1]:
          muster&&side.stock[0]>=2*mouths?std::max(timberLeft,side.stock[1]-(mouths+6)/7):timberLeft;
      if(bowyer&&(armsTimber>=bowTimber||r.choice==Job::Archer||defend)){
        if(r.choice==Job::Archer){job=Job::Smith;target=range;}
        else bid(Job::Smith,range,119,1);
      }else if(forge&&forgeOrder(t,side,armsTimber,r.choice==Job::Smith)!=Resource::Count)
        bid(Job::Smith,forge,76,1);
      if(!officer){
        const int places=1+std::min(2,int(t.adults.size())/32);
        if(volunteer)bid(Job::Watch,camp,152,1);
        else if((guards<recruits||r.choice==Job::Watch)&&canTrain(t,r,Job::Watch))
          bid(Job::Watch,barracks,(guards<t.watch.guards?118:86)+family.memory/4,std::min(places,recruits-guards));
        if((archers<bowmen||r.choice==Job::Archer)&&canTrain(t,r,Job::Archer)&&
           (r.choice==Job::Archer||r.possessions[Resource::Bow]||t.armoury[Resource::Bow]>waitingBows))
          bid(Job::Archer,range,(archers<t.watch.archers?116:84)+family.memory/4,std::min(places,bowmen-archers));
      }
      auto& shop=t.textiles;
      bool tailorable=false;
      if(tailor&&market)for(auto& buyer:t.adults){
        if(buyer.directed||buyer.post.duty==Duty::Expedition||!buyer.want.active()||buyer.fitting||buyer.visit.active()||buyer.budget<priceOf(t,buyer.want))continue;
        auto costs=recipe(buyer.want);
        if(std::ranges::all_of(goods,[&](auto g){return costs[g]<=t.balance(side,g);})){tailorable=true;break;}
      }
      if(tailorable)bid(Job::Tailor,tailor,82,2);
      if(shop.stock[Resource::Hide]&&timberLeft>0&&(m.wanted[Resource::Leather]||r.choice==Job::Tan))
        bid(Job::Tan,tannery,61,1);
      if((m.wanted[Resource::Cloth]&&shop.stock[Resource::Wool]>=3)||
         (m.wanted[Resource::Dye]&&side.stock[0]>int(t.adults.size())*2&&timberLeft>0))
        bid(Job::Weave,loom,66,1);
      if(m.wanted[Resource::Wool]||r.choice==Job::Shepherd||t.bonus[int(Job::Shepherd)])
        bid(Job::Shepherd,pasture,64,2);
      if(market&&!m.office.resident){
        auto offer=shipment(player,t,r);
        if(offer.quantity){
          int i=warIndex(ingredient(offer.good)?Resource::Food:offer.good);
          bool urgent=offer.buy&&i>=0&&t.war.demand[i].shortage()&&t.war.demand[i].pressure>0;
          const bool equip=offer.buy&&armament(offer.good)&&
             (!t.armoury[offer.good]||afraid||strength.vacancies());
          bid(Job::Trade,market,urgent?112:equip?107:m.request.quantity?98:53,1);
        }
      }
    }
    if(target&&accept(r,u,job,target,false,0,&claims)){
      if(!callForWork(r,u))continue;
      claims.record(r,u);
      ++assigned[int(job)];
      if(job==Job::Smith&&r.agreement.good==Resource::Bow)++makingBows;
      if(job==Job::Archer&&r.choice==Job::Archer&&r.agreement.issue.loan(Resource::Bow))--waitingBows;
      if(job==Job::Build){
        if(target==projectId)++civicCrew;
        for(auto& [id,n]:bays)if(id==target){
          u.order.wallCrew=fortification(w.objects[id].kind);
          ++n;
          ++wallCrew;
        }
      }
      if(job==Job::Sow)field=emptyPlot();
      if(job==Job::Food)reserveCrop(r);
      continue;
    }
    if(r.choice==Job::Auto&&settled&&w.tick-r.lastOuting>tickRate*5&&
       (commission(r,u,claims)||outing(r,u,true,claims)))continue;
    if(u.order.task!=Task::Idle)w.issue(u,{});
  }
}
} // namespace battle::rts
