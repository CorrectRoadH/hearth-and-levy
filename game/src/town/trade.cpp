#include "community.hpp"

namespace battle::rts {
using enum Resource;
TradeRequest Community::shipment(int player,const TownView& t)const{
  auto& side=w.sides[player];
  auto& m=t.market;
  if(!m.open)return {};
  if(m.request.quantity){
    auto q=m.request;
    if(q.partner>=0){
      auto& o=m.listings[q.partner];
      if(!o.serial||o.serial!=q.serial||!w.valid(o.market)||side.stock[3]<q.quantity*o.price)return {};
      return q;
    }
    int price=post.quote(q.good,q.buy);
    if(q.buy){
      if(post.stock[q.good]<q.quantity||side.stock[3]<q.quantity*price)return {};
    }else if(t.balance(side,q.good)<q.quantity||post.stock[Gold]<q.quantity*price)return {};
    return q;
  }
  if(!m.automatic)return {};
  // A stalled project can draw on the trading post, subject to the
  // town's own reserve and the post's real inventory. Do not buy and
  // resell the same shipment or send two carts for one shortfall.
  int purse=std::max(0,side.stock[3]-m.goal[Gold]-18);
  if(m.office.resident){
    auto chosen=guidedTrade(player,t,purse);
    if(chosen.quantity)return chosen;
    if(m.office.abroad(TradePolicy::Tax))return {};
  }
  // A trader can bring emergency equipment before the ore chain is
  // operational. The same post stock, cart journey and treasury apply.
  if(t.raidTick>=0&&w.tick-t.raidTick<2*day&&m.wanted[Kit]){
    int ready=t.armour+w.count(player,Kind::Guard)+w.count(player,Kind::Bowman);
    for(auto& r:t.adults){
      if(r.agreement.kit)++ready;
      if(r.job==Job::Trade&&r.agreement.good==Kit)ready+=r.agreement.quota;
    }
    int amount=std::min({3-ready,post.stock[Kit],purse/post.quote(Kit,true)});
    if(amount>0)return {Kit,amount,true};
  }
  for(auto g:{Food,Wood,Stone}){
    int stock=t.balance(side,g);
    int need=m.wanted[g];
    if(g==Food&&stock>int(t.adults.size())*2)continue;
    if(g==Wood&&need<24)continue;
    if(g==Stone&&need<20)continue;
    if(std::ranges::any_of(t.adults,[&](auto& r){
      return r.job==Job::Trade&&r.agreement.good==g&&r.agreement.active();
    }))continue;
    int load=std::min({need,18,post.stock[g],purse/post.quote(g,true)});
    if(load>=8)return {g,load,true};
  }
  // Stock the council's requested reserve before a road is cut. Buy only
  // surplus-funded kits when there is no smithy, with meals and timber covered.
  if(m.wanted[Kit]&&m.goal[Kit]>t.armour&&!w.count(player,Kind::Forge,false)&&
      side.stock[0]>=2*int(t.adults.size())&&side.stock[1]>=m.goal[Wood]){
    int amount=std::min({m.wanted[Kit],m.goal[Kit]-t.armour,3,post.stock[Kit],purse/post.quote(Kit,true)});
    if(amount>0)return {Kit,amount,true};
  }
  TradeRequest best;
  int score=0;
  for(auto g:goods){
    if(m.wanted[g])continue;
    // Preserve the actual reserves, including imminent building costs.
    int extra=t.balance(side,g)-m.goal[g];
    if(g==Food)extra=std::min(extra,side.stock[0]-int(t.adults.size())*4);
    if(g==Wood)extra=std::min(extra,side.stock[1]-155);
    if(crop(g))extra=std::min(extra,t.granary[g]-8);
    if(g==Kit)continue;
    if(m.office.abroad(TradePolicy::Defence)&&(g==Stone||g==Wood||g==Ore))continue;
    int quote=post.quote(g,false);
    int count=std::min({extra,18,post.stock[Gold]/quote});
    if(count<8)continue;
    int value=count*quote+std::min(60,extra/3);
    if(value>score){best={g,count,false};score=value;}
  }
  return best;
}
bool Community::dispatch(Resident& r,Object& u,int market){
  auto& a=r.agreement;
  auto& t=towns[u.owner];
  auto& side=w.sides[u.owner];
  if(!w.valid(market)||u.load)return false;
  auto q=shipment(u.owner,t);
  Offer lot=q.partner<0?Offer{}:towns[q.partner].market.listings[q.partner];
  if(q.partner>=0&&(!lot.serial||lot.serial!=q.serial))return false;
  int destination=q.partner<0?w.nearest(-1,u.p,Kind::Post):lot.market;
  if(!destination||!q.quantity)return false;
  a.good=q.good;a.quota=q.quantity;
  a.partner=q.partner;
  a.price=q.partner<0?post.quote(q.good,q.buy):lot.price;
  a.progress=0;
  int total=a.price*q.quantity;
  // Reserve the counterparty's payment once. All players draw from the
  // same post stock. The cart carries only its own half of the exchange.
  if(q.buy){
    if(q.partner<0)post.stock[q.good]-=q.quantity;
    else{
      // Claim a unique, funded lot before another player can dispatch.
      towns[q.partner].market.listings[q.partner]={};
      listings();
    }
    side.stock[3]-=total;
    a.stage=Delivery::Import;
    u.cargo=Gold;u.load=total;
  }else{
    post.stock[Gold]-=total;t.balance(side,q.good)-=q.quantity;
    a.stage=Delivery::Export;
    u.cargo=q.good;u.load=q.quantity;
  }
  t.log(w.tick,r,Entry::Dispatched,a.good,a.quota,total);
  t.market.request={};
  u.home=market;
  r.workplace=destination;
  w.issue(u,{Task::Trade,destination,w.objects[destination].p});
  return true;
}
void Community::trade(Resident& r,Object& u){
  auto& a=r.agreement;
  if(!u.load||!w.valid(r.workplace)||!w.valid(u.home)||
      w.objects[r.workplace].kind!=(a.partner<0?Kind::Post:Kind::Market)||
      w.objects[r.workplace].owner!=a.partner||u.order.target!=r.workplace){
    cancel(r,u);return;
  }
  if(!w.approach(u,w.objects[r.workplace],1.4f))return;
  if(a.stage==Delivery::Import){
    if(a.partner<0)post.stock[Gold]+=u.load;
    else{
      auto& seller=w.sides[a.partner];
      seller.stock[3]+=u.load;
      seller.earned+=u.load;
      towns[a.partner].record(w.tick,Entry::Exported,a.good,a.quota,u.load);
    }
    u.cargo=a.good;u.load=a.quota;
  }else if(a.stage==Delivery::Export){
    post.stock[a.good]+=u.load;
    u.cargo=Gold;u.load=a.price*a.quota;
  }else{
    cancel(r,u);return;
  }
  a.progress=1;
  a.stage=Delivery::Returning;
  returnLoad(r,u);
}
} // namespace battle::rts
