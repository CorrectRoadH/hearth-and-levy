#include "community.hpp"
#include "rts/homes.hpp"

namespace battle::rts {
using enum Kind;
namespace {
void role(Object& u,Kind next){
  if(u.kind==next)return;
  const int hp=spec(next).hp;
  u.hp=std::max(1,hp*u.hp/u.maxHp);
  u.maxHp=hp;u.kind=next;u.built=spec(next).seconds*tickRate*100;
}
}
void Community::leave(Object& u){
  if(!u.inside)return;
  auto& b=w.objects[u.inside];
  std::erase(b.sheltered,u.id);
  u.inside=0;
  if(residence(b.kind)&&w.valid(b.id)){
    u.prev=u.p=homeDoor(b,w.config.slots[b.owner].faction);
    u.angle=u.lastAngle=b.angle;
    if(!w.nav.clear(u.landing)||distance(u.landing,b.p)>b.radius()+3.f)
      u.landing=w.nearby(b.p,b.radius()+.94f,u.id);
    u.doorway=-b.id;
  }else u.prev=u.p=w.nearby(b.p,b.radius()+.94f,u.id);
  w.issue(u,{});
}
void Community::demobilise(Resident& r,Object& u){
  auto& t=towns[u.owner];
  if(military(u.kind)){
    if(r.personalKit)++r.possessions[Resource::Kit];
    else ++t.armour;
    t.log(w.tick,r,Entry::Returned,Resource::Kit,1);
    r.personalKit=false;
  }
  r.post={};r.nextPay=r.unpaidSince=0;
  role(u,Worker);
  u.home=0;
  r.job=Job::Auto;
  w.issue(u,{});
}
// Quote from spendable balances. A group order can price each consecutive
// shift before interrupting anybody, and a cart can budget its own wage.
ShiftPay TownView::shiftPay(const Resident& r,Job job,int gold,int meals)const{
  int duty=charter==Charter::Wages?0:charter==Charter::Reciprocal?1:3;
  int pay=(job==Job::Build?1:job==Job::Trade?3:2)+bonus[int(job)];
  bool volunteer=r.services<duty&&!bonus[int(job)]&&meals>8;
  if(volunteer||(gold<pay&&duty&&meals>0))return {0,1};
  if(gold>=pay)return {pay};
  // An emergency share is earned only out of successful production.
  if(duty&&(job==Job::Food||job==Job::Cook||job==Job::Sow))return {0,0,true};
  return {};
}
bool Community::accept(Resident& r,Object& u,Job job,int site,bool personal,int customer,const HarvestClaims* claims){
  if(r.visit.active()||!jobAllowed(job,w.personSeed(u.id))||!w.valid(u.id)||u.load||r.agreement.active()||u.kind!=Worker||u.inside)return false;
  auto& t=towns[u.owner];
  auto& side=w.sides[u.owner];
  Agreement a;
  a.begin=w.tick;
  a.due=w.tick+tickRate*(job==Job::Trade?90:personal?24:34);
  if(job==Job::Explore){
    if(!personal)return false;
    a.due=w.tick+tickRate*13;
  }else{
    if(!w.valid(site))return false;
    const auto& b=w.objects[site];
    // A shift includes the walk to work. Leave time for detours and the
    // contracted work itself. Returning goods already have a separate stage.
    const float metres=std::max(0.f,distance(u.p,b.p)-b.radius());
    const int budget=int(std::ceil(metres*1.1f))+14;
    a.due=std::max(a.due,w.tick+tickRate*std::min(3*day/tickRate,budget));
    if(harvest(job)){
      if(!resource(b.kind)||!b.complete()||!b.amount||!w.sight[u.owner].at(b.p))return false;
      if(b.kind==Farm&&(b.owner!=u.owner||personal))return false;
      if(b.kind==Ore){
        int mine=w.nearest(u.owner,b.p,Depot);
        if(!mine||distance(w.objects[mine].p,b.p)>9)return false;
      }
      a.good=b.kind==Farm?b.field.planted:material(b.kind);
      if(gathering(a.good)!=job)return false;
      // Set the actual quantity before locking either the customer's
      // payment or a public wage. Direct orders retain their chosen site.
      int available=claims&&b.kind!=Farm?claims->available(b):b.amount;
      if(!available)return false;
      a.quota=std::min(available,personal?7:14);
    }else{
      if(personal||b.owner!=u.owner||!building(b.kind))return false;
      if(job==Job::Build){
        if(b.complete()&&b.hp>=b.maxHp)return false;
        a.good=b.kind==Wall?Resource::Stone:Resource::Wood;
        a.quota=5*tickRate;
      }else{
        Kind required=job==Job::Smith?Forge:job==Job::Watch?Barracks:job==Job::Archer?Range:
                      job==Job::Trade?Market:job==Job::Shepherd?Pasture:job==Job::Weave?Weaver:
                      job==Job::Tan?Tannery:job==Job::Tailor?Tailor:job==Job::Sow?Farm:job==Job::Cook?Town:Count;
        const bool drill=job==Job::Watch&&b.kind==Town&&site==side.base&&t.emergencyDrill(w,u.owner);
        if((b.kind!=required&&!drill)||!b.complete())return false;
        a.quota=job==Job::Trade?1:6*tickRate;
        a.good=job==Job::Trade?Resource::Gold:Resource::Kit;
        if((job==Job::Sow||job==Job::Cook)&&!prepareFood(u,job,site,a))return false;
        if(textileJob(job)&&!prepare(r,u,job,site,a))return false;
        if(job==Job::Smith){a.wood=2;a.ore=4;}
        if(job==Job::Watch||job==Job::Archer){
          a.wood=job==Job::Archer?bowTimber:0;
          a.kit=true;a.ownKit=r.possessions[Resource::Kit]>0;
          if(!a.ownKit&&!t.armour)return false;
        }
        if(side.stock[1]<a.wood||side.ore<a.ore)return false;
      }
    }
  }
  if(customer){
    auto it=std::ranges::lower_bound(t.families,customer,{},&Family::id);
    if(!personal||it==t.families.end()||it->id!=customer||!w.valid(it->house)||
       t.families[r.family].id==customer||(job!=Job::Food&&job!=Job::Timber))return false;
    a.price=t.market.price[a.good];
    if(!a.price)return false;
    auto supply=t.provisions(w);
    int remaining=supply[it-t.families.begin()].forGood(a.good).shortage();
    int budget=it->coins-(job==Job::Food?0:it->policy.savings);
    a.quota=std::min({a.quota,std::max(0,budget)/a.price,job==Job::Food?4:2,remaining});
    if(!a.quota)return false;
    a.pact=Pact::Household;
    a.client=customer;
    a.coins=a.price*a.quota;
    it->coins-=a.coins;
    it->held+=a.coins;
  }else if(personal){
    a.pact=Pact::Personal;
  }else{
    // The charter pays an agreed shift in provisions or coin. Never
    // change the beneficiary or price once the resident has accepted it.
    auto pay=t.shiftPay(r,job,side.stock[3],side.stock[0]);
    if(!pay.funded())return false;
    a.pact=pay.coins?Pact::Wage:Pact::Service;
    a.coins=pay.coins;a.meals=pay.meals;a.share=pay.share;
    side.stock[3]-=a.coins;t.heldCoins+=a.coins;
    side.stock[0]-=a.meals;t.heldMeals+=a.meals;
  }
  side.stock[1]-=a.wood;side.ore-=a.ore;
  if(a.kit){
    if(a.ownKit)--r.possessions[Resource::Kit];else --t.armour;
  }
  if(job==Job::Trade||job==Job::Explore)u.travelBonus=r.skills.rate(job)-100;
  else if(!harvest(job)&&job!=Job::Build)
    a.quota=std::max(1,a.quota*100/r.skills.rate(job));
  a.ticket=t.nextTicket++;
  r.agreement=a;r.job=job;r.workplace=site;r.since=w.tick;
  if(production(job))startCraft(r,u);
  if(job==Job::Sow)w.objects[site].field.sower=r.id;
  t.log(w.tick,r,customer?Entry::Commissioned:personal?Entry::Personal:a.pact==Pact::Service?Entry::Service:Entry::Hired,a.good,
        harvest(job)?a.quota:a.meals,a.coins,customer);
  if(job!=Job::Explore){
    Task action=job==Job::Sow?Task::Sow:job==Job::Shepherd?Task::Tend:harvest(job)?Task::Gather:job==Job::Build?Task::Build:Task::Garrison;
    w.issue(u,{action,site,w.objects[site].p});
    if((job==Job::Watch||job==Job::Archer)&&t.watch.alert(w.tick))u.urgent=true;
  }
  return true;
}
void Community::settle(Resident& r,Object& u,bool success){
  const Agreement a=r.agreement;
  if(!a.active())return;
  const int previousIncome=r.earned;
  auto& t=towns[u.owner];
  auto& f=t.families[r.family];
  auto& side=w.sides[u.owner];
  if(r.job==Job::Sow||r.job==Job::Cook)endFood(r,u,success);
  if(textileJob(r.job))endCraft(r,u,success);
  if(a.pact==Pact::Household){
    auto it=std::ranges::lower_bound(t.families,a.client,{},&Family::id);
    if(it!=t.families.end()&&it->id==a.client){
      int earned=success?a.price*std::min(a.progress,a.quota):0;
      it->held-=a.coins;
      it->coins+=a.coins-earned;t.pay(r,earned);
      if(earned){
        if(a.good==Resource::Food)it->pantry+=a.progress;else it->firewood+=a.progress;
        t.log(w.tick,r,Entry::Supplied,a.good,a.progress,earned,it->id);
      }
      if(earned<a.coins)t.log(w.tick,r,Entry::Refunded,a.good,0,a.coins-earned,it->id);
    }
  }else if(a.personal()){
    r.lastOuting=w.tick;
    if(success)++r.outings;
  }else{
    t.heldCoins-=a.coins;t.heldMeals-=a.meals;
    if(!success){
      side.stock[1]+=a.wood;side.ore+=a.ore;
      if(a.kit){
        if(a.ownKit)++r.possessions[Resource::Kit];else ++t.armour;
      }
    }
    // Carry sub-coin credits across interrupted work. Recalling a
    // woodcutter after a single stroke cannot collect a whole wage.
    int coins=success?a.coins:0;
    if(a.coins&&((r.job==Job::Build&&!success)||(harvest(r.job)&&success&&a.progress<a.quota))){
      constexpr int units=4200;
      int value=a.coins*units*std::min(a.progress,a.quota)/std::max(1,a.quota)+r.credit;
      coins=std::min(a.coins,value/units);
      r.credit=value%units;
    }
    int meals=success?a.meals:0;
    if(success&&a.share)++r.services;
    if(coins){
      t.pay(r,coins);
      t.log(w.tick,r,Entry::Wages,a.good,a.progress,coins);
    }
    if(meals){
      f.pantry+=meals;++r.services;
      t.log(w.tick,r,Entry::Rations,Resource::Food,meals);
    }
    if(a.coins>coins||a.meals>meals){
      side.stock[3]+=a.coins-coins;
      side.stock[0]+=a.meals-meals;
      t.log(w.tick,r,Entry::Refunded,Resource::Food,a.meals-meals,a.coins-coins);
    }
  }
  if(a.publicWork())releasePremium(r,u,success);
  if(success&&u.alive()){
    // Partial loads earn proportionate practice. Recalling empty
    // hands, failed deliveries and cancelled fittings teach nothing.
    int practice=25;
    if(harvest(r.job))practice=25*std::min(a.progress,a.quota)/std::max(1,a.quota);
    if(r.job==Job::Build)practice=std::min(25,a.progress/4);
    r.skills.learn(skillFor(r.job),practice,w.config.skills);
    ambitions[u.owner].settled(w,t,r,u,previousIncome);
  }
  u.travelBonus=0;
  r.deliverySince=-1;
  r.agreement={};r.workplace=0;r.since=w.tick;
  if(!u.alive())return;
  leave(u);
  u.tradePartner=-1;
  if(u.kind==Trader)demobilise(r,u);
  if(!military(u.kind))r.job=Job::Auto;
  w.issue(u,{});
}
void Community::cancel(Resident& r,Object& u,bool lost){
  auto& a=r.agreement;
  if(!a.active())return;
  if(u.load&&!lost){returnLoad(r,u);return;}
  if(lost&&u.load){
    auto& t=towns[u.owner];
    unlock(a);
    t.log(w.tick,r,Entry::Lost,u.cargo,u.load);
    u.load=0;
  }
  settle(r,u,false);
}
void Community::returnLoad(Resident& r,Object& u){
  auto& a=r.agreement;
  if(!a.active()||!u.load)return;
  auto& t=towns[u.owner];
  if(a.stage==Delivery::Import||a.stage==Delivery::Export){
    // Aborted before the exchange. Unlock the other side's escrow.
    u.tradePartner=-1;
    unlock(a);
    a.progress=0;
  }
  a.stage=Delivery::Returning;
  r.deliverySince=-1;
  int home=0;
  if(a.personal())home=t.families[r.family].house;
  else if(a.client){
    if(auto* client=t.household(a.client))home=client->house;
  }else if(r.job==Job::Trade){
    home=u.home;
    // A returning cart can unload at the hall if the market is under fire.
    if(t.watch.alert(w.tick)&&w.valid(home)&&distance(w.objects[home].p,t.watch.lastSeen)<17.f&&
       distance(w.sides[u.owner].capital,t.watch.lastSeen)>distance(w.objects[home].p,t.watch.lastSeen))
      home=w.sides[u.owner].base;
  }
  if(!w.valid(home))home=w.nearestStore(u.owner,u.p);
  if(!home)home=w.sides[u.owner].base;
  if(w.valid(home))w.issue(u,{Task::Deposit,home,w.objects[home].p});
}
void Community::deliver(Resident& r,Object& u){
  auto& t=towns[u.owner];
  auto& side=w.sides[u.owner];
  auto& a=r.agreement;
  if(!u.load||a.stage!=Delivery::Returning){cancel(r,u);return;}
  int recipient=u.inside?u.inside:u.order.target;
  if(!w.valid(recipient)||w.objects[recipient].owner!=u.owner){
    returnLoad(r,u);return;
  }
  auto& b=w.objects[recipient];
  if(residence(b.kind)){
    if(u.controlled()){
      if(distance(u.p,homeDoor(b,w.config.slots[u.owner].faction))>drive::doorReach)return;
    }else if(!u.inside){
      if(!w.walkToDoor(u,b))return;
      u.inside=b.id;b.sheltered.push_back(u.id);
      r.deliverySince=w.tick;
      w.issue(u,{});
      return;
    }
    if(!u.controlled()&&w.tick-r.deliverySince<tickRate)return;
  }else if(!w.approach(u,b,drive::storeReach))return;
  const bool trip=r.job==Job::Trade;
  if(a.pact==Pact::Household){
    // Commit both halves in settle() after physical delivery.
    a.progress=u.load;
  }else if(a.personal()){
    r.possessions[u.cargo]+=u.load;
    t.log(w.tick,r,Entry::Gathered,u.cargo,u.load);
  }else{
    if(a.share&&r.job==Job::Food){
      --u.load;
      ++r.possessions[u.cargo];
      t.log(w.tick,r,Entry::Gathered,u.cargo,1);
    }
    t.balance(side,u.cargo)+=u.load;
    creditDelivery(r,u);
    if(!trip||a.progress){
      if(u.cargo==Resource::Food)countGoal(u.owner,TownGoal::Food,u.load);
      if(u.cargo==Resource::Wood||u.cargo==Resource::Stone)countGoal(u.owner,TownGoal::Housing,u.load);
    }
    if(trip&&a.progress){
      ++side.trips;
      if(u.cargo==Resource::Gold)t.market.office.receipts+=u.load;
      else t.market.office.spent+=a.price*a.quota;
      if(u.cargo==Resource::Gold)side.earned+=u.load;
      t.log(w.tick,r,u.cargo==Resource::Gold?Entry::Exported:Entry::Imported,a.good,a.quota,a.price*a.quota);
      w.effect(Effect::Profit,u,u.cargo==Resource::Gold?u.load:0);
    }else{
      if(!trip&&u.cargo<=Resource::Stone)side.collected[int(u.cargo)]+=u.load;
      if(u.load)t.log(w.tick,r,Entry::Stored,u.cargo,u.load);
    }
  }
  u.load=0;
  settle(r,u,!trip||a.progress>0);
}
// Staff and a player collecting a bill of trade share the same escrow,
// cart, route and store. Collection alone never earns a trading wage.
bool Community::launchCart(Resident& r,Object& u,int market){
  if(!dispatch(r,u,market)){settle(r,u,false);return false;}
  role(u,Trader);
  return true;
}
void Community::finishStation(Resident& r,Object& u){
  auto& t=towns[u.owner];
  auto& a=r.agreement;
  // Direct control keeps the resident at the workstation entrance in view.
  // Both paths advance the same reserved shift and settle it exactly once.
  const bool hands=u.controlled()&&u.stance==Stance::Work&&u.order.task==Task::Garrison&&
      u.order.target==r.workplace&&interaction(w,u,u.angle,u.lookPitch)==r.workplace;
  if(!w.valid(r.workplace)||(!hands&&(!u.inside||u.inside!=r.workplace))){cancel(r,u);return;}
  if(r.job==Job::Trade){
    int home=u.inside;
    leave(u);
    launchCart(r,u,home);
    return;
  }
  if(++a.progress<a.quota)return;
  bool complete=textileJob(r.job)||r.job==Job::Cook;
  if(r.job==Job::Smith&&a.ore==4&&a.wood==2){
    ++t.armour;
    t.log(w.tick,r,Entry::Forged,Resource::Kit,1);
    complete=true;
  }
  bool bow=r.job==Job::Archer;
  if((r.job==Job::Watch||bow)&&a.kit&&jobAllowed(r.job,w.personSeed(r.id))){
    r.personalKit=a.ownKit;
    r.nextPay=w.tick+day/4;r.post={};
    role(u,bow?Bowman:Guard);
    t.log(w.tick,r,Entry::Equipped,Resource::Kit,1);
    complete=true;
  }
  settle(r,u,complete);
}
} // namespace battle::rts
