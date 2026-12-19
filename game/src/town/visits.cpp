#include "community.hpp"

namespace battle::rts {
// Pending goods, garments and money are held in the resident's visit,
// outside of spendable stock. No extra cargo or sale is created on retry.
void Community::visit(Resident& r,Object& u){
  auto& v=r.visit;
  if(!v.active())return;
  auto& f=towns[u.owner].families[r.family];
  if(!u.alive()||v.house!=f.house||!w.valid(v.destination)||
     w.objects[v.destination].owner!=u.owner||v.due<=w.tick){
    finishVisit(r,u,false);return;
  }
  if(r.agreement.active()||u.load||u.enemy)return;
  if(u.inside!=v.destination){
    v.insideSince=-1;
    if(u.inside)leave(u);
    if(u.order.task!=Task::Garrison||u.order.target!=v.destination)
      w.issue(u,{Task::Garrison,v.destination,w.objects[v.destination].p});
    return;
  }
  if(v.insideSince<0)v.insideSince=w.tick;
  int duration=v.changing()?2*tickRate:tickRate+std::min(tickRate,v.quantity*2);
  if(w.tick-v.insideSince<duration)return;
  if(v.action==Allocation::ProvisionHome&&!v.atHome()){
    leave(u);
    v.destination=v.house;v.insideSince=-1;
    return;
  }
  finishVisit(r,u,true);
}
void Community::finishVisit(Resident& r,Object& u,bool success){
  auto& t=towns[u.owner];
  auto& side=w.sides[u.owner];
  auto& f=t.families[r.family];
  auto v=r.visit;
  if(!v.active())return;
  r.visit={};
  auto* h=t.chest(v.house);
  if(!w.valid(v.house)||!h||h->family!=f.id)h=nullptr;
  if(v.reservesRoom()&&!h)success=false;
  if(v.changing()){
    if(success&&v.garment.style.fits(people::bodyFor(w.config.seed+r.id))){
      auto& worn=r.clothes[int(v.slot)];
      f.store(v.slot,worn);
      worn=v.garment;
      u.outfit[v.slot]=worn.style;
      t.log(w.tick,r,Entry::Swapped,garment(v.slot),1);
    }else f.store(v.slot,v.garment);
  }else{
    if(success)r.tradeAfter=w.tick+day/4;
    int n=v.quantity;
    auto g=v.good;
    int& owned=r.possessions[g];
    int& stock=t.balance(side,g);
    using enum Allocation;
    switch(v.action){
      case Grant:case Buy:
        if(success){owned+=n;side.stock[3]+=v.payment;}
        else{stock+=n;f.coins+=v.payment;}
        break;
      case ProvisionHome:
        if(success)h->stock[g]+=n;else stock+=n;
        break;
      case Deposit:
        if(success)h->stock[g]+=n;else owned+=n;
        break;
      case Withdraw:case StockPantry:
        if(!success){
          if(h)h->stock[g]+=n;else f.inheritance[g]+=n;
        }else if(v.action==StockPantry)(g==Resource::Food?f.pantry:f.firewood)+=n;
        else owned+=n;
        break;
      case Sell:
        if(success){stock+=n;f.coins+=v.payment;}
        else{owned+=n;side.stock[3]+=v.payment;}
        break;
      default:break;
    }
    Entry reason=v.action==Sell?Entry::Purchased:v.action==Buy?Entry::Sold:
      v.action==Deposit?Entry::StoredAtHome:v.action==Withdraw||v.action==StockPantry?
      Entry::WithdrawnAtHome:Entry::Allocated;
    t.log(w.tick,r,success?reason:Entry::Refunded,g,n,v.payment);
  }
  if(!u.alive()||r.agreement.active())return;
  bool stay=u.inside==f.house&&f.house&&r.choice==Job::Auto&&r.freeUntil<=w.tick&&
            (hour(w.tick)>=21||hour(w.tick)<6)&&!military(u.kind);
  if(!stay){
    leave(u);w.issue(u,{});
  }
}
} // namespace battle::rts
