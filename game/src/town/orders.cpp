#include "community.hpp"
#include "layout.hpp"
#include "siege.hpp"

namespace battle::rts {
using enum Kind;
namespace {
bool allowed(Kind k) {
  return residence(k) || k==Armoury || k==Wharf || k == Farm || k == Market || k == Forge || k == Depot || k == Barracks || k == Range ||
         k == Tower || fortification(k) || (k>=Pasture&&k<=Manor);
}
}
bool Community::suitable(int player, Kind k, Point point)const {
  if(!allowed(k)||!w.canPlace(player,k,point))return false;
  if(k!=Depot)return true;
  int seam=w.deposit(player,Ore,point);
  return seam&&distance(w.objects[seam].p,point)<=9;
}
int Community::project(int player, Kind k, Point point) {
  auto &side=w.sides[player];
  if(!suitable(player,k,point)||!side.canPay(spec(k).cost))return 0;
  int id=w.spawn(k,player,point,false);
  if(id){
    if(!fortification(k)){
      auto& b=w.objects[id];
      b.angle=b.lastAngle=streetFacing(w,b);
    }
    auto cost=spec(k).cost;
    side.pay(cost);
    for(int i=0;i<3;++i)if(cost[i])towns[player].record(w.tick,Entry::Materials,Resource(i),cost[i]);
  }
  return id;
}

std::string Community::request(int player, const Command &c) {
  return applyOrder(player,c,false);
}

std::string Community::applyOrder(int player,const Command& c,bool opening){
  if(player<0||player>=players||(!camps[player]&&w.sides[player].defeated>=0)||w.finished()||c.value<0||
     c.target<0||c.target>65535||c.value>65535||c.ids.size()>maxSelection||c.append)
    return "Invalid town request.";
  if(!std::isfinite(c.p.x)||!std::isfinite(c.p.z)||std::abs(c.p.x)>edge||std::abs(c.p.z)>edge)
    return "Outside the map.";
  if(c.verb==Verb::Hero)return heroOrder(player,c);
  // A hero has one identity, never a second command channel into the town.
  if(w.config.slots[player].hero&&!opening){
    const auto& life=view(player);
    const int id=life.hero.resident;
    if(!id)return "Your journey has ended.";
    if(c.verb==Verb::Possess||c.verb==Verb::Direct||c.verb==Verb::Relinquish){
      if(c.target!=id)return "You can only control your hero.";
      return control(player,c);
    }
    if(camps[player]||life.control.resident!=id)return "Take control of your hero first.";
    const bool personal=(c.verb==Verb::SwapGarment||
        (c.verb==Verb::Allocate&&c.target!=int(Allocation::Grant)&&c.target!=int(Allocation::ProvisionHome)))&&
        c.ids.size()==3&&c.ids[0]==id;
    const bool counter=c.verb==Verb::Counter&&c.value!=int(CounterAction::Import)&&
                       c.value!=int(CounterAction::Export);
    if(!counter&&!(c.verb==Verb::Errand&&c.target==id)&&!personal)
      return "Your town is governed by its council.";
  }
  auto& t=towns[player];
  auto& m=t.market;
  if(!machines[player].empty()&&c.verb!=Verb::FieldOrder&&c.verb!=Verb::Train){
    auto assigned=[&](int id){auto* r=t.find(id);return r&&siegePost(w,*r);};
    if((c.verb==Verb::Possess&&assigned(c.target))||
       ((c.verb==Verb::Assign||c.verb==Verb::Release||c.verb==Verb::Go||c.verb==Verb::Hold||
         c.verb==Verb::Patrol||c.verb==Verb::Stop||c.verb==Verb::AttackMove||c.verb==Verb::Target||
         c.verb==Verb::TimeOff||c.verb==Verb::Justice||c.verb==Verb::Ordnance)&&
        std::ranges::any_of(c.ids,assigned)))
      return "Use field orders to direct or release a siege crew.";
  }
  if(c.verb==Verb::Counter)return counter(player,c);
  const bool counter=(c.verb==Verb::Allocate||c.verb==Verb::SwapGarment)&&c.ids.size()==3&&
      c.ids[0]==t.control.resident;
  if(t.control.resident&&!counter&&std::ranges::find(c.ids,t.control.resident)!=c.ids.end())
    return "Return to the town view before reassigning this resident.";
  if(c.verb!=Verb::FieldOrder)for(int id:c.ids)
    if(w.valid(id)&&w.objects[id].owner==player&&w.objects[id].afloat&&
       (c.verb==Verb::Assign||c.verb==Verb::Release||c.verb==Verb::Go||c.verb==Verb::Hold||
        c.verb==Verb::Patrol||c.verb==Verb::Stop||c.verb==Verb::AttackMove||c.verb==Verb::Target||
        c.verb==Verb::TimeOff||c.verb==Verb::Justice||c.verb==Verb::Ordnance))
      return "Recall the fishing crew through Field orders or the wharf first.";
  switch(c.verb){
    case Verb::Train:return fitRam(player,c);
    case Verb::Fishery:return fishery(player,c);
    case Verb::Possess:case Verb::Direct:case Verb::Relinquish:return control(player,c);
    case Verb::WallLine:return fortify(player,c);
    case Verb::Relations:return relations(player,c);
    case Verb::Justice:return justice(player,c);
    case Verb::Ordnance:return ordnance(player,c);
    case Verb::FieldOrder:return fieldOrder(player,c);
    case Verb::Project:
    case Verb::Plan:{
      if(!c.ids.empty()||c.value>=kinds)
        return "Choose a town project.";
      auto k=Kind(c.value);
      auto plan=k==Gate?t.gateSite(w,player,c.p):Proposal{k,c.p};
      if(!suitable(player,k,plan.site))
        return "Choose visible, clear ground. A mine needs a nearby ore seam.";
      if(t.reserved(k,plan.site))return "Site already reserved.";
      if(c.verb==Verb::Project){
        int id=fortification(k)?wallSection(player,plan,0):project(player,k,plan.site);
        if(!id)return "Insufficient public supplies. Submit a plan to gather them.";
      }else{
        if(t.plans.size()>=t.planLimit)return "Six plans are already waiting.";
        t.plans.push_back(plan);
      }
      prices(player,t,nextProject(player,t));
      return {};
    }
    case Verb::CancelPlan:
      if(!c.ids.empty()||c.value>=int(t.plans.size()))return "No plan in this slot.";
      t.plans.erase(t.plans.begin()+c.value);
      prices(player,t,nextProject(player,t));
      return {};
    case Verb::Pledge:
      if(!c.ids.empty()||c.value<=0||c.value>=int(Job::Explore)||c.target>5)
        return "Choose a job and a bonus from 0 to 5.";
      t.bonus[c.value]=c.target;
      return {};
    case Verb::Reserve:
      if(!c.ids.empty()||c.value>=int(Resource::Hat)||
         c.target>(armament(Resource(c.value))?32:c.value==int(Resource::Gold)?200:500))
        return "Invalid reserve target.";
      m.goal[Resource(c.value)]=c.target;
      prices(player,t,nextProject(player,t));
      return {};
    case Verb::Charter:
      if(!c.ids.empty()||c.value>=int(Charter::Count))return "Unknown charter.";
      t.charter=Charter(c.value);
      return {};
    case Verb::TradeOffice:return tradeOffice(player,c);
    case Verb::TradePolicy:
      if(!c.ids.empty()||c.value>1)return "Unknown trade policy.";
      m.automatic=c.value!=0;
      return {};
    case Verb::Buy:case Verb::Sell:case Verb::Cancel:
    case Verb::Offer:case Verb::Withdraw:case Verb::TakeOffer:
      return marketOrder(player,c);
    case Verb::Surrender:{
      relinquish(player);
      withdraw(player);
      auto error=w.apply(player,c);
      if(error.empty()){
        for(int owner=0;owner<players;++owner)settleLosses(owner);
        listings();
      }
      return error;
    }
    case Verb::Formation:return w.apply(player,c);
    case Verb::Research:return study(player,c);
    case Verb::Rally:{
      auto& side=w.sides[player];
      if(!c.ids.empty()||c.target||c.value>1)return "Choose where new troops gather.";
      if(c.value&&!w.nav.clear(c.p))return "Choose open ground for the flag.";
      side.rallied=c.value!=0;
      side.rally=c.value?c.p:Point{};
      return {};
    }
    case Verb::War:return warOrder(player,c);
    case Verb::Errand:return errandOrder(player,c);
    case Verb::Leadership:return leaderOrder(player,c);
    case Verb::WatchPlan:return watchPlan(player,c);
    case Verb::Household:return houseRule(player,c);
    case Verb::Allocate:case Verb::SwapGarment:return allocate(player,c);
    case Verb::CropPlan:{
      if(!c.ids.empty()||!w.valid(c.target)||c.value>int(Resource::Count)||
         (c.value!=int(Resource::Count)&&!crop(Resource(c.value))))return "Choose a field and a crop.";
      auto& farm=w.objects[c.target];
      if(farm.owner!=player||farm.kind!=Farm||!farm.complete())return "Choose one of your completed fields.";
      farm.field.plan=Resource(c.value);
      return {};
    }
    case Verb::Commission:case Verb::ClearCommission:{
      if(c.ids.size()!=1||!w.valid(c.ids.front())||w.objects[c.ids.front()].owner!=player)
        return "Choose your own residents.";
      auto it=std::ranges::lower_bound(t.adults,c.ids.front(),{},&Resident::id);
      if(it==t.adults.end()||it->id!=c.ids.front())return "Choose a resident.";
      if(it->fitting||it->visit.changing())return "The tailor is already making this garment.";
      if(c.verb==Verb::ClearCommission){it->want=it->preferenceOrder={};it->commissionLimit=0;return {};}
      if(c.value>=people::garmentCount||!c.style.valid())return "Unknown garment or style.";
      if(!c.style.fits(people::bodyFor(w.personSeed(it->id))))return "Choose a cut made for this resident.";
      it->preferenceOrder={people::Slot(c.value),c.style};it->want=it->preferenceOrder;it->commissionLimit=0;
      return {};
    }
    case Verb::Assign:case Verb::Release:case Verb::TimeOff:case Verb::Go:case Verb::Patrol:
    case Verb::AttackMove:case Verb::Stop:case Verb::Hold:case Verb::Target:break;
    default:return "Buildings cannot produce people. Set a project or assign a resident.";
  }
  bool assign=c.verb==Verb::Assign||c.verb==Verb::Release||c.verb==Verb::TimeOff;
  if(c.ids.empty()||(c.verb==Verb::Assign&&c.value>=int(Job::Explore))||
     (c.verb==Verb::TimeOff&&(c.value>=int(Job::Count)||
      (c.value&&c.value!=int(Job::Explore)&&!harvest(Job(c.value))))))
    return "Select residents and a valid job.";
  bool target=c.verb==Verb::Target;
  if(target&&(!w.valid(c.target)||!w.visible(player,w.objects[c.target])))return "Target out of sight.";
  // Check every ID before giving any orders. Never interrupt a delivery
  // with a second job or expose the first half of an invalid group order.
  std::vector<Resident*> group;
  auto ids=c.ids;
  std::ranges::sort(ids);
  if(std::ranges::adjacent_find(ids)!=ids.end())return "Duplicate resident.";
  Job directed=Job::Auto;
  const Job choice=c.verb==Verb::Assign?Job(c.value):Job::Auto;
  auto standingDown=[&](const Object& u){
    return u.levy||((u.kind==Guard||u.kind==Spear)&&choice!=Job::Watch)||
           (u.kind==Bowman&&choice!=Job::Archer);
  };
  std::vector<int> returns;
  returns.reserve(ids.size());
  for(int id:ids){
    auto it=std::ranges::lower_bound(t.adults,id,{},&Resident::id);
    if(it==t.adults.end()||it->id!=id||!w.valid(id)||w.objects[id].owner!=player)
      return "Choose your own residents.";
    auto& u=w.objects[id];
    if(c.verb==Verb::Assign&&!jobAllowed(Job(c.value),w.personSeed(id)))
      return "Only men can serve on the armoured watch or train as archers.";
    if(it->trip.active())return "Recall this traveller using Orders before assigning a job.";
    if(t.committed(*it))return "This soldier must complete the supply mission first.";
    int site=0;
    if(assign&&it->visit.action==Allocation::Discharge)
      return "Wait for the equipment to reach the yard.";
    if(assign&&standingDown(u)&&it->equipped.borrowed&&!(it->post.duty==Duty::Expedition&&u.levy)){
      if(it->visit.active()||u.load)return "Finish the current delivery before returning borrowed equipment.";
      site=dischargeSite(u);
      if(!site)return "No standing armoury, training yard or town hall can accept the loan.";
    }
    returns.push_back(site);
    if(it->visit.active()&&!assign&&c.verb!=Verb::Stop)return "Stop the current errand first.";
    if(u.load&&!assign&&c.verb!=Verb::Stop)return "Recall or finish the delivery first.";
    if(target){
      const auto& b=w.objects[c.target];
      Task action=w.target(u,b).task;
      if(action==Task::Trade||action==Task::Deposit)return "Use the market to order a shipment.";
      if(action==Task::Gather||action==Task::Build){
        directed=action==Task::Build?Job::Build:gathering(material(b.kind));
        if(b.kind==Farm&&action==Task::Gather&&!b.amount){
          if(!b.field.empty())return "This crop is still growing.";
          if(ids.size()!=1||seedFor(t,b.field)==Resource::Count)return "Choose one planter and an available seed.";
          directed=Job::Sow;
        }else if(action==Task::Gather&&(!harvest(directed)||!b.amount))return "No goods here.";
        if(b.kind==Ore){
          int depot=w.nearest(player,b.p,Depot);
          if(!depot||distance(w.objects[depot].p,b.p)>9)return "Build a mine near that seam first.";
        }
      }
    }
    group.push_back(&*it);
  }
  if(directed!=Job::Auto&&std::ranges::any_of(group,[&](auto* r){return w.objects[r->id].kind!=Worker;}))
    return "Select civilian workers.";
  if(directed!=Job::Auto){
    // Check the entire group against spendable stores before cancelling
    // any existing agreement. Issuing an order cannot borrow future refunds.
    int coins=w.sides[player].stock[3],meals=w.sides[player].stock[0];
    for(auto* r:group){
      auto pay=t.shiftPay(*r,directed,coins,meals);
      if(!pay.funded())return "Insufficient funds for the entire group.";
      coins-=pay.coins;meals-=pay.meals;
    }
  }
  for(size_t i=0;i<group.size();++i){
    auto& r=*group[i];
    auto& u=w.objects[r.id];
    if(t.errand.active()&&t.errand.resident==r.id)finishErrand(player,false);
    if(r.post.duty==Duty::Expedition)interruptDuty(t,r,u);
    else if(!assign||military(u.kind))clearPost(t,r);
    const bool standDown=assign&&standingDown(u);
    if(c.verb==Verb::Stop){
      r.freeUntil=0;r.preference=Job::Auto;
      if(r.visit.active())finishVisit(r,u,false);
    }
    if(assign){
      if(u.levy){u.travelBonus=0;u.recon=false;}
      r.directed=r.equipping=false;
      if(!returns[i])u.levy=false;
      r.fieldRole=FieldRole::None;
      if(m.office.resident==r.id&&(c.verb==Verb::Release||(c.verb==Verb::Assign&&Job(c.value)!=Job::Trade)))
        m.office.resident=0;
      r.choice=choice;
      r.preference=c.verb==Verb::TimeOff?Job(c.value):Job::Auto;
      r.freeUntil=c.verb==Verb::TimeOff?w.tick+day/4:0;
      r.manualUntil=0;
      if(r.agreement.active()&&(r.agreement.stage==Delivery::Returning||
        (r.job==r.choice&&r.agreement.publicWork())))continue;
    }
    if(u.load){
      if(r.agreement.stage!=Delivery::Returning)returnLoad(r,u);
      continue;
    }
    if(r.agreement.active())cancel(r,u);
    leave(u);
    if(assign){
      if(returns[i]){beginDischarge(r,u,returns[i]);continue;}
      if(standDown)demobilise(r,u);
      w.issue(u,{});
      continue;
    }
    if(c.verb==Verb::Stop){w.issue(u,{});r.manualUntil=w.tick+tickRate*3;continue;}
    if(directed!=Job::Auto){
      r.manualUntil=0;
      if(!accept(r,u,directed,c.target))return "No funds for that contract.";
    }else{
      r.manualUntil=w.tick+day/4;
      if(military(u.kind))r.post={Duty::Field};
    }
  }
  if(assign||directed!=Job::Auto||c.verb==Verb::Stop)return {};
  return w.apply(player,c);
}
} // namespace battle::rts
