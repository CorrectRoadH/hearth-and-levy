#include "community.hpp"
#include <ranges>

namespace battle::rts {
using enum Kind;

void Community::found(World &w) {
  w.managed = true;
  w.householdVictory = true;
  w.generate();
}
Community::Community(World &world) : w(world) {
  for(auto &t:towns)t.adults.reserve(w.config.limit);
  // Form households without changing the ID order used in snapshots.
  for(int id:w.actors)if(w.objects[id].kind!=Ram&&!bandit(w.objects[id].owner))
    towns[w.objects[id].owner].adults.push_back({id,-1});
  for(auto& t:towns)for(auto& adult:t.adults){
    if(adult.family>=0)continue;
    adult.family=int(t.families.size());
    t.families.emplace_back().id=t.nextFamily++;
    Resident* mate=nullptr;
    for(auto& candidate:t.adults){
      if(candidate.family>=0)continue;
      if(!mate)mate=&candidate;
      if(people::bodyFor(w.personSeed(adult.id))!=people::bodyFor(w.personSeed(candidate.id))){
        mate=&candidate;break;
      }
    }
    if(mate)mate->family=adult.family;
  }
  for(auto& t:towns)for(auto& r:t.adults){
    equip(t,r,w.objects[r.id]);
    r.equipped.pieces=w.objects[r.id].arms;
  }
  if(w.config.map==Map::Frontier){
    post.stock[Resource::Wood]=36;
    post.stock[Resource::Ore]=16;
  }
  for(int i=0;i<players;++i)if(w.sides[i].defeated<0){
    auto& t=towns[i];
    if(w.config.slots[i].delegated())t.war.policy=WarPolicy::Delegate;
    const bool established=w.config.map==Map::Frontier;
    for(auto g:crops)t.granary[g]=established?18:4;
    if(established){
      housing(i,t);
      t.armoury[Resource::Sword]=12;
      t.armoury[Resource::WarSpear]=2;
      t.armoury[Resource::Bow]=6;
      t.armoury[Resource::Shield]=8;
      t.armoury[Resource::HideCoat]=6;
      t.armoury[Resource::Gambeson]=5;
      t.armoury[Resource::Mail]=3;
      t.armoury[Resource::Plate]=1;
      for(auto& family:t.families)family.firewood=1;
    }else if(w.householdVictory&&t.adults.size()>=4){
      foundingArms(w,t);
    }
    t.textiles.stock[Resource::Hide]=2;
    for(int n=0;n<4;n++)breed(i,w.sides[i].capital,2*day+n*day/7);
    clothingNeeds(i,t);
    prices(i,t,nextProject(i,t));
  }
  if(!w.config.muster)beginHeroes();
}
void Community::disconnect(int player){
  if(player<0||player>=players)return;
  relinquish(player);
  camps[player].reset();
  w.ledBands[player]=false;
  towns[player].hero={};
  w.config.slots[player].hero=false;
  while(!machines[player].empty())releaseCrew(player,machines[player].back());
  finishErrand(player,false);
  // Keep the seat's identity and alliances. Use the managed bot's planning,
  // trade and treaty rules without activating the skirmish AI.
  auto& slot=w.config.slots[player];
  if(player>0&&slot.seat==Seat::Human&&w.sides[player].defeated<0)slot.seat=Seat::Normal;
  towns[player].war.policy=WarPolicy::Delegate;
  for(auto& r:towns[player].adults){
    r.manualUntil=0;
    if(r.post.duty==Duty::Expedition)continue;
    r.directed=r.equipping=false;r.fieldRole=FieldRole::None;
    if(w.valid(r.id))w.objects[r.id].levy=false;
    r.choice=r.preference=Job::Auto;
    r.freeUntil=0;
    // A field order belongs to the departing player. The watch must be
    // able to post these soldiers again. Leave physical deliveries alone.
    if(r.post.duty==Duty::Field)r.post={};
    if(r.post.duty==Duty::Expedition||r.post.duty==Duty::Shelter||r.visit.active())continue;
    if(!r.agreement.active()&&w.valid(r.id)){
      auto& u=w.objects[r.id];
      // Soldiers dismissed under signed terms still need safe passage home.
      if(u.order.passage>=0)continue;
      leave(u);
      w.issue(u,{});
    }
  }
  w.disconnect(player);
}

// Combat deaths, possession and field orders can change membership between
// council meetings. Release the posting and its contribution together.
void Community::clearPost(TownView& t,Resident& r){
  if(r.post.duty==Duty::Expedition){
    --t.war.away;
    t.war.carried-=r.post.spoils;
    finishExpedition(t,r,w.objects[r.id]);
    return;
  }
  r.post={};
}

// A surrender can end a match before another simulation tick. Finalise the
// same household, control and campaign state as a defeat on the battlefield
// before publishing that last private view.
void Community::settleLosses(int player){
  auto& t=towns[player];
  if(!w.boats.empty())settleFleet(player);
  const bool defeated=w.sides[player].defeated>=0;
  if(t.control.resident&&(!w.valid(t.control.resident)||w.finished()||defeated))
    relinquish(player);
  if(defeated||w.finished()||(t.errand.active()&&!w.valid(t.errand.resident)))
    finishErrand(player,false);
  if(t.leader.resident&&(defeated||!w.valid(t.leader.resident))){
    if(!defeated&&!w.finished()&&!w.config.slots[player].delegated())
      w.notify(player,"Your leader has died. Appoint a successor in Town.",w.sides[player].capital);
    appoint(player,0);
  }
  removeDead(player,t);
  for(auto& f:t.families)if(f.house&&!w.valid(f.house))salvage(t,f);
  const bool displaced=std::erase_if(t.homes,[&](const HouseChest& home){return !w.valid(home.house);})!=0;
  if(!defeated&&(displaced||w.finished())){
    for(auto& r:t.adults){
      auto& u=w.objects[r.id];
      // Eviction interrupts unloading. Reroute the original contract
      // and load before publishing an outdoor courier to the guest.
      if(r.deliverySince>=0&&!u.inside)returnLoad(r,u);
      const auto& v=r.visit;
      if(!w.finished()||!v.active())continue;
      // Victory skips visit() below. Refund only errands whose collection
      // point or receiving household disappeared in the final volley.
      const auto* buyer=v.buyer?t.household(v.buyer):nullptr;
      if(!w.valid(v.destination)||v.house!=t.families[r.family].house||
         (v.buyer&&(!buyer||!w.valid(buyer->house))))
        finishVisit(r,u,false);
    }
  }
  auto& war=t.war;
  if(defeated){
    war.ready=war.reserve=0;
    if(war.stage==WarStage::Return)bringHome(player);
    else if(war.active())recall(player,WarOutcome::Losses);
  }else if(((war.declared()||war.stage==WarStage::Collect)&&(w.finished()||w.sides[war.rival].defeated>=0))||
           (war.stage==WarStage::Scout&&w.finished())){
    recall(player,WarOutcome::Empty);
  }
}

void Community::removeDead(int,TownView& t){
  // Banked belongings pass to the family. Cargo and equipment on the
  // battlefield are lost. Release undelivered contracts exactly once.
  bool changed=false;
  for(auto& worker:t.adults)if(worker.agreement.craft.wearer&&!w.valid(worker.agreement.craft.wearer))
    cancel(worker,w.objects[worker.id],!w.valid(worker.id));
  for(auto& r:t.adults)if(!w.valid(r.id)){
    auto& u=w.objects[r.id];
    if(t.market.office.resident==r.id)t.market.office.resident=0;
    if(r.visit.active())finishVisit(r,u,false);
    cancel(r,u,true);
    auto& estate=t.families[r.family].inheritance;
    for(int i=0;i<people::garmentCount;++i)
      t.families[r.family].store(people::Slot(i),r.clothes[i]);
    for(auto g:goods)estate[g]+=r.possessions[g];
    if(r.post.spoils)t.log(w.tick,r,Entry::Lost,t.war.reason,r.post.spoils);
    clearPost(t,r);
    for(auto g:militaryGoods)if(r.equipped.pieces.has(g))t.log(w.tick,r,Entry::Lost,g,1);
    if(auto g=r.equipped.pieces.weapon;improvised(g))
      t.log(w.tick,r,Entry::Lost,g,g==Resource::Stick?1:u.stones);
    t.families[r.family].coins+=r.pocket;
    changed=true;
  }
  if(!changed)return;
  std::erase_if(t.adults,[&](const auto& r){return !w.valid(r.id);});
  compactHouseholds(t);
}
void Community::compactHouseholds(TownView& t){
  // An orphan's share stays with the household until a child comes of age.
  std::vector<int> index(t.families.size(),-1);
  for(auto& r:t.adults)index[r.family]=0;
  int heir=-1;
  for(int i=0;i<int(t.families.size());++i){
    if(index[i]>=0 || !t.families[i].children.empty()){heir=i;break;}
  }
  if(heir<0)return;
  // Withdraw private orders before compacting extinct households. Work
  // already gathered remains with the carrier and the buyer's heirs keep
  // the refunded purse. Household indices are never stored in a contract.
  for(auto& r:t.adults){
    // A seller can outlive the last member of the buying family.
    // Refund its funds before the estate is passed on and indices move.
    if(int id=r.visit.buyer){
      auto* buyer=t.household(id);
      if(buyer&&buyer->children.empty()&&index[buyer-t.families.data()]<0)
        finishVisit(r,w.objects[r.id],false);
    }
    auto& a=r.agreement;
    if(!a.client)continue;
    auto it=std::ranges::lower_bound(t.families,a.client,{},&Family::id);
    if(it==t.families.end()||it->id!=a.client||!it->children.empty()||
       index[it-t.families.begin()]>=0)continue;
    it->held-=a.coins;it->coins+=a.coins;
    t.log(w.tick,r,Entry::Refunded,a.good,0,a.coins,a.client);
    a.coins=a.client=a.price=0;a.pact=Pact::Personal;
    auto& u=w.objects[r.id];
    if(u.load)returnLoad(r,u);else cancel(r,u);
  }
  for(int i=0;i<int(t.families.size());++i){
    auto& f=t.families[i];
    if(index[i]<0&&f.children.empty()){
      salvage(t,f);
      auto& next=t.families[heir];
      next.coins+=f.coins;
      next.pantry+=f.pantry;
      next.firewood+=f.firewood;
      for(size_t k=0;k<f.spares.size();k++){
        if(f.spares[k].serial&&(!next.spares[k].serial||next.spares[k].condition<f.spares[k].condition))
          next.spares[k]=f.spares[k];
      }
      for(auto g:goods)next.inheritance[g]+=f.inheritance[g];
      if(f.coins||f.pantry)t.log(w.tick,{0,heir},Entry::Inherited,Resource::Food,f.pantry,f.coins,f.id);
    }
  }
  int live=0;
  for(int i=0;i<int(t.families.size());++i){
    if(index[i]<0&&t.families[i].children.empty())continue;
    index[i]=live;
    if(i!=live)t.families[live]=std::move(t.families[i]);
    ++live;
  }
  t.families.resize(live);
  for(auto& r:t.adults)r.family=index[r.family];
  pollFamilies(t);
}

namespace {
bool canStartFamily(const Resident& a,const Resident& b,const World& world){
  if(people::bodyFor(world.personSeed(a.id))==people::bodyFor(world.personSeed(b.id)))return false;
  for(int parent:a.parents)if(parent&&(parent==b.id||parent==b.parents[0]||parent==b.parents[1]))return false;
  return a.id!=b.parents[0]&&a.id!=b.parents[1];
}
}
// Grown residents can leave together once two households have an extra adult.
// Their starting food and money come out of their families' existing supplies.
void Community::growFamilies(TownView &t) {
  std::vector<int> count(t.families.size());
  for (auto &a : t.adults)
    ++count[a.family];
  Resident *first = nullptr;
  for (auto &a : std::views::reverse(t.adults)) {
    if (a.trip.active() || a.directed || a.fitting || a.visit.active() || a.agreement.conscripted || count[a.family] <= 2 || !t.families[a.family].house)
      continue;
    if (!first) {
      first = &a;
      continue;
    }
    if (first->family == a.family||!canStartFamily(*first,a,w))
      continue;
    Family next;
    next.id = t.nextFamily++;
    next.coins = next.pantry = 0;
    int index = int(t.families.size());
    for (auto *member : {first, &a}) {
      auto &source = t.families[member->family];
      int n = count[member->family]--;
      int coins = source.coins / n, food = source.pantry / n;
      source.coins -= coins;
      next.coins += coins;
      source.pantry -= food;
      next.pantry += food;
      next.memory = std::max(next.memory, source.memory);
      member->family = index;
    }
    t.families.push_back(next);
    first = nullptr;
  }
}
void Community::needs(int player, TownView &t) {
  auto &side = w.sides[player];
  growFamilies(t);
  housing(player,t);
  int headcount = int(t.adults.size());
  for (auto &family : t.families)
    headcount += int(family.children.size());
  bool raid = side.warning >= 0 && side.warning > t.raidTick;
  if (raid)
    t.raidTick = side.warning;
  for (int i = 0; i < int(t.families.size()); i++) {
    auto &f = t.families[i];
    if (raid)
      f.memory = std::min(100, f.memory + 62);
    else if (w.tick % (day / 6) == 0 && f.memory)
      --f.memory;
    int adults = int(std::ranges::count(t.adults, i, &Resident::family));
    int mouths = adults + int(f.children.size());
    if (!mouths) {
      f.house = 0;
      continue;
    }
    if (!f.house)
      continue;
    if (!f.children.empty() && w.tick - f.children.front().born >= 3 * day) {
      auto &home = w.objects[f.house];
      int id = w.spawn(Worker, player, w.nearby(home.p, home.radius() + 1, w.tick + i));
      if (id) {
        t.adults.push_back({id, i});
        auto& grown=t.adults.back();
        auto& child=f.children.front();
        grown.skills=child.skills;grown.parents=child.parents;grown.born=child.born;
        equip(t,grown,w.objects[id]);
        ++t.adultsGrown;
        f.children.erase(f.children.begin());
      }
    }
    auto* pantry=t.chest(f.house);
    int meals=f.pantry+(pantry?pantry->stock[Resource::Food]:0);
    if (w.tick % day == 0 && adults >= 2 && mouths < householdSize(w.objects[f.house].kind) && !f.hunger && meals >= mouths + 2 && f.coins >= 4 &&
        headcount < w.config.limit) {
      const Resident* parents[2]{};
      for(auto& adult:t.adults)if(adult.family==i){
        if(!parents[0])parents[0]=&adult;
        else if(canStartFamily(*parents[0],adult,w)){parents[1]=&adult;break;}
      }
      if(!parents[1])continue;
      Child child;
      child.born=w.tick;
      for(int p=0;p<2;p++){
        child.parents[p]=parents[p]->id;
        uint32_t roll=hash(w.config.seed+uint32_t(w.tick)*17u+f.id*281u+parents[p]->id*719u);
        child.skills.inherit(parents[p]->skills,roll,w.config.skills);
      }
      f.children.push_back(child);
      ++f.births;
      ++t.births;
      ++headcount;
      int fromKitchen=std::min(2,f.pantry);
      f.pantry-=fromKitchen;
      if(fromKitchen<2)pantry->stock[Resource::Food]-=2-fromKitchen;
      w.notify(player, "A child was born.", w.objects[f.house].p);
    }
  }
}
void Community::step() {
  if(w.finished())return;
  for(int player=0;player<players;++player){
    const auto& c=view(player).control;
    if(c.resident&&(!w.valid(c.resident)||w.tick-controllers[player].received>=drive::releaseAfter))
      relinquish(player);
  }
  secureGates();
  w.advance(this);
  flock();
  sail();
  growCrops();
  borders();
  if(!coppice.empty()&&w.tick%tickRate==0)growTimber();
  listings();
  for(int player=0;player<players;player++){
    auto& t=towns[player];
    settleLosses(player);
    if(!machines[player].empty())siegeWork(player);
    if(w.sides[player].defeated>=0||w.finished())continue;
    watch(player,t);
    scoutTown(player,t);
    fieldService(player,t);
    maintainErrand(player);
    for(auto& r:t.adults){
      auto& u=w.objects[r.id];
      if(u.inside&&!w.valid(u.inside))leave(u);
      if(u.controlled()){
        // Indoors, World::unit is suspended. Recover as on the street and
        // leave orders and control with the same player until they exit.
        if(u.inside&&w.tick>=u.recover){
          u.endurance=std::min(drive::full,u.endurance+9);
          t.control.stamina=u.endurance;
        }
        continue;
      }
      if(r.agreement.active()&&u.inside&&r.post.duty!=Duty::Shelter){
        if(r.deliverySince>=0)deliver(r,u);
        else if(u.inside==r.workplace)finishStation(r,u);
      }
      if(r.visit.active())visit(r,u);
    }
    if(w.tick%tickRate){
      // An appointment may have arrived between scheduling ticks.
      if(t.leader.until&&w.tick>=t.leader.until)govern(player);
      continue;
    }
    if(!(w.tick%day))for(auto& r:t.adults)r.services=0;
    for(auto& r:t.adults){
      auto& cash=w.sides[player].stock[3];
      if(r.marchOwed&&cash>=r.marchOwed){
        cash-=r.marchOwed;
        t.pay(r,r.marchOwed);
        t.log(w.tick,r,Entry::Wages,Resource::Gold,0,r.marchOwed);
        r.marchOwed=0;
      }
      auto& estate=t.families[r.family].inheritance;
      for(auto g:goods)if(estate[g]){
        r.possessions[g]+=estate[g];r.tradeAfter=w.tick+day/4;
        t.log(w.tick,r,Entry::Inherited,g,estate[g]);
        estate[g]=0;
      }
    }
    prices(player,t,nextProject(player,t));
    keepWatch(player,t);
    saveUp(player,t);
    if(w.tick%(day/4)==0)feed(player,t);
    needs(player,t);
    govern(player);
    casework(player,t);
    marketDay(player,t);
    clothingNeeds(player,t);
    const Kind project=nextProject(player,t);
    const auto arriving=prices(player,t,project);
    deliberate(player,t,project,arriving);
    offerSurplus(player,t);
    campaign(player,t);
    improve(player,t);
    postErrand(player);
    schedule(player,t);
    prices(player,t,nextProject(player,t));
  }
  banditTurn();
  refreshHeroes();
  for(int player=0;player<players;++player)
    if(towns[player].control.resident)refreshCounter(player);
}
} // namespace battle::rts
