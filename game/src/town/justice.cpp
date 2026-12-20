#include "community.hpp"

namespace battle::rts {
namespace {
bool owing(const Resident& r,int now){
  return r.debt>0&&r.deadline>0&&now>=r.deadline;
}
bool soleCarer(const TownView& t,const Resident& r){
  return !t.families[r.family].children.empty()&&
    std::ranges::none_of(t.adults,[&](const Resident& other){
      return other.id!=r.id&&r.family==other.family;
    });
}
}

bool TownView::canExile(const Resident& r,int tick)const{
  return (r.offences>=2||owing(r,tick))&&r.id!=hero.resident&&r.id!=leader.resident&&r.id!=control.resident&&
         !r.equipped.borrowed&&!r.trip.active()&&r.post.duty!=Duty::Expedition&&
         !(r.post.duty==Duty::Field&&r.post.site)&&adults.size()>1&&!soleCarer(*this,r);
}
std::string Community::justice(int player,const Command& c){
  auto& t=towns[player];
  auto* person=c.ids.size()==1?t.find(c.ids.front()):nullptr;
  if(c.value>=int(Justice::Count)||c.target||!person||!w.valid(person->id)||
     w.objects[person->id].owner!=player||(!person->offences&&!person->debt))
    return "Choose a resident with an open case.";
  auto& r=*person;
  auto& f=t.families[r.family];
  auto& u=w.objects[r.id];
  if(Justice(c.value)==Justice::Pardon){
    t.log(w.tick,r,Entry::Pardoned,Resource::Gold,0,r.debt);
    r.debt=r.deadline=r.offences=0;
    f.civic.trust=std::min(100,f.civic.trust+3);
    pollFamilies(t);
    return {};
  }
  if(Justice(c.value)==Justice::Restitution){
    if(!r.debt)return "There is no outstanding debt.";
    const int own=std::min(r.pocket,r.debt);
    const int balance=r.debt-own;
    const int mouths=int(f.children.size()+std::ranges::count(t.adults,r.family,&Resident::family));
    if(balance>0&&balance>f.spareCoins(mouths,t.foodPrice))return "This family cannot pay without losing meal money.";
    r.pocket-=own;f.coins-=balance;
    w.sides[player].stock[3]+=r.debt;
    t.log(w.tick,r,Entry::Repaid,Resource::Gold,0,r.debt);
    r.debt=r.deadline=0;
    r.offences=std::max(0,r.offences-1);
    return {};
  }
  if(r.equipped.borrowed)return "Return all town loans before exile.";
  if(r.trip.active()||r.post.duty==Duty::Expedition||(r.post.duty==Duty::Field&&r.post.site))
    return "Recall this resident or stand the crew down before exile.";
  if(!t.canExile(r,w.tick))
    return "Exile requires repeat misconduct or overdue debt. Protect leaders, the last resident and sole carers.";
  // Resolve both sides of every local promise before membership changes.
  // Personal goods travel with the exile. The family keeps its own chest.
  interruptDuty(t,r,u);
  demobilise(r,u);
  r.directed=r.equipping=false;
  r.fieldRole=FieldRole::None;
  r.choice=Job::Auto;
  r.want=r.preferenceOrder={};
  wearOwn(t,r,u,w.personSeed(r.id),w.tick);
  t.log(w.tick,r,Entry::Exiled,Resource::Gold,0,r.debt);
  f.civic.trust=std::max(0,f.civic.trust-12);
  const int id=r.id;
  Resident exile=std::move(r);
  t.adults.erase(t.adults.begin()+(&r-t.adults.data()));
  outlaw(std::move(exile));
  compactHouseholds(t);
  prices(player,t,nextProject(player,t));
  pollFamilies(t);
  w.notify(player,"An exile left for the borderlands.",w.objects[id].p);
  return {};
}

void Community::casework(int player,TownView& t){
  if(w.tick%day!=day/3)return;
  auto& side=w.sides[player];
  int expel=0;
  for(auto& r:t.adults){
    auto& f=t.families[r.family];
    const auto& u=w.objects[r.id];
    if(r.directed||u.controlled()||u.afloat||r.agreement.active()||r.visit.active()||u.enemy||r.fitting||
       r.post.duty==Duty::Expedition||t.leader.resident==r.id)continue;
    // Desperate residents may take a ration from nearby stores. No theft
    // is reported unless stock really changed hands. No failed path, death
    // or player-cancelled contract is counted as misconduct.
    if(f.hunger>=3&&!f.pantry&&f.coins<t.foodPrice&&side.stock[0]>0&&u.active()&&
       distance(u.p,side.capital)<14.f&&r.debt==0){
      --side.stock[0];++f.pantry;
      r.offences=std::min(65535,r.offences+2);
      r.debt=std::max(1,t.foodPrice);r.deadline=w.tick+day;
      t.log(w.tick,r,Entry::Theft,Resource::Food,1,r.debt);
    }
    if(r.debt>0&&r.pocket>=r.debt){
      r.pocket-=r.debt;side.stock[3]+=r.debt;
      t.log(w.tick,r,Entry::Repaid,Resource::Gold,0,r.debt);
      r.debt=r.deadline=0;
      r.offences=std::max(0,r.offences-1);
    }
    if(!expel&&w.config.slots[player].delegated()&&t.adults.size()>=8&&
       (owing(r,w.tick)||r.offences>=3)&&t.canExile(r,w.tick)&&
       (w.config.slots[player].raiders()||f.civic.unhappy()||r.offences>=3))
      expel=r.id;
  }
  if(expel)justice(player,{Verb::Justice,int(Justice::Exile),0,{},{expel}});
}
} // namespace battle::rts
