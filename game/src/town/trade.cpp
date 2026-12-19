#include "community.hpp"

namespace battle::rts {
using enum Resource;
namespace {
int afterHire(const TownView &t, const Realm &side, const Resident &r) {
  // On reaching the market, this cart's pay has already left the treasury.
  if (r.job == Job::Trade && r.agreement.active())
    return side.stock[3];
  auto pay = t.shiftPay(r, Job::Trade, side.stock[3], side.stock[0]);
  return pay.funded() ? side.stock[3] - pay.coins : -1;
}
} // namespace

// The host's common post and the discovered lots are the only suppliers.
// A listing is indivisible and the seller is paid only on the cart's arrival.
TradeRequest Community::purchase(int player, const TownView &t, Resource good, int need, int purse,
                                 int minimum) const {
  if (need < minimum || purse <= 0)
    return {};
  const int quote = post.quote(good, true);
  int units = std::min({need, 18, post.stock[good], purse / quote});
  if (units < minimum || !w.nearest(-1, w.sides[player].capital, Kind::Post))
    units = 0;
  TradeRequest pick{good, units, true};
  int best = units ? quote : 26;
  for (int i = 0; i < players; ++i) {
    const auto &lot = t.market.listings[i];
    if (i == player || !lot.serial || lot.good != good || lot.price > best ||
        lot.quantity < minimum || lot.quantity > need ||
        !w.valid(lot.market) || lot.price * lot.quantity > purse)
      continue;
    pick = {good, lot.quantity, true, i, lot.serial};
    best = lot.price;
  }
  return pick;
}

TradeRequest Community::relief(int player, const TownView &t, int cash) const {
  const auto &m = t.market;
  if (!m.open || !m.automatic || m.request.quantity)
    return {};

  // The emergency purse can spend the regular trading cushion but cannot
  // draw on a council's gold reserve, private purses or wages in escrow.
  if (cash < 0) {
    // A council has no named applicant yet. Find a feasible shift before
    // delaying a decision for a purchase nobody could afford to carry.
    const auto &side = w.sides[player];
    for (const auto &r : t.adults) {
      const auto &u = w.objects[r.id];
      if (u.kind != Kind::Worker || u.controlled() || r.manualUntil > w.tick || r.freeUntil > w.tick ||
          (m.office.resident && m.office.resident != r.id) ||
          (r.choice != Job::Auto && r.choice != Job::Trade))
        continue;
      cash = std::max(cash, afterHire(t, side, r));
      if (cash == side.stock[3])
        break;
    }
  }
  int purse = cash - m.goal[Gold];
  if (purse <= 0)
    return {};
  int priority = 0;
  TradeRequest order;
  for (size_t i = 0; i < warGoods.size(); ++i) {
    auto good = warGoods[i];
    const auto &d = t.war.demand[i];
    if (d.pressure < 12 || d.shortage() <= 0 || (good != Food && m.office.abroad(TradePolicy::Tax)))
      continue;
    int score = d.pressure + (good == Food ? 100 : 0);
    if (score <= priority)
      continue;
    // A scarce good may still have a small delivery coming. Let that
    // contract settle before sending another cart for the same reason.
    if (std::ranges::any_of(t.adults, [&](const Resident &r) {
          return r.job == Job::Trade && r.agreement.active() && r.agreement.good == good;
        }))
      continue;
    auto offer = purchase(player, t, good, d.shortage(), purse);
    if (offer.quantity) {
      priority = score;
      order = offer;
    }
  }
  return order;
}

// A bonus is optional. It must not displace the requested lot, reduce a
// relief shipment or leave a trader stuck in a hire/refund loop. Ask the
// dispatch code for the same quote with the proposed bonus held back.
int Community::tradePremium(int player, const Resident &trader) const {
  const auto &t = towns[player];
  const int cash = afterHire(t, w.sides[player], trader);
  const int extra = t.leader.extraPay(cash);
  if (!extra)
    return 0;
  const auto order = shipment(player, t, trader, extra);
  if (!order.quantity || (!t.market.request.quantity && order != shipment(player, t, trader)))
    return 0;
  if (order.buy && t.leader.entrusted()) {
    const int price = order.partner < 0 ? post.quote(order.good, true)
                                        : t.market.listings[order.partner].price;
    return t.leader.extraPay(cash - order.quantity * price);
  }
  return extra;
}

TradeRequest Community::shipment(int player,const TownView& t,const Resident& trader,int premium)const{
  auto& side=w.sides[player];
  auto& m=t.market;
  if(!m.open)return {};
  const int cash=afterHire(t,side,trader)-premium;
  if(cash<0)return {};
  if(m.request.quantity){
    auto q=m.request;
    if(q.partner>=0){
      auto& o=m.listings[q.partner];
      if(!o.serial||o.serial!=q.serial||!w.valid(o.market)||cash<q.quantity*o.price)return {};
      return q;
    }
    int price=post.quote(q.good,q.buy);
    if(q.buy){
      if(post.stock[q.good]<q.quantity||cash<q.quantity*price)return {};
    }else if(t.balance(side,q.good)<q.quantity||post.stock[Gold]<q.quantity*price)return {};
    return q;
  }
  if(!m.automatic)return {};
  if(auto urgent=relief(player,t,cash);urgent.quantity)return urgent;
  if(auto grain=grainRelief(player,t,cash-m.goal[Gold]);grain.quantity)return grain;
  // A stalled project can draw on the trading post, subject to the
  // town's own reserve and the post's real inventory. Do not buy and
  // resell the same shipment or send two carts for one shortfall.
  int purse=std::max(0,cash-m.goal[Gold]-18);
  if(m.office.resident){
    auto chosen=guidedTrade(player,t,purse);
    if(chosen.quantity)return chosen;
    if(m.office.abroad(TradePolicy::Tax))return {};
  }
  if(w.config.slots[player].bot() && purse>0){
    // Ordinary purchases can also fill real orders from neighbouring
    // markets. A bot only knows the listings exposed by its own traders.
    for(auto good:warGoods){
      if(!m.wanted[good] || (good==Ore&&!w.count(player,Kind::Forge)))continue;
      auto order=purchase(player,t,good,m.wanted[good],purse);
      if(order.partner>=0)return order;
    }
  }
  // A posted complement is a real order for equipment. Let a town
  // without a smithy import its first kits while carpenters raise the
  // training yard. A trader, wages, reserves and delivery still apply.
  if((t.watch.guards||t.watch.archers||t.leader.defenceOrder())&&
     !w.count(player,Kind::Forge)&&m.wanted[Kit]&&
     side.stock[0]>=int(t.adults.size())&&w.count(player,Kind::Farm,false)){
    const auto watch=t.watchReport(w,player);
    const int need=std::min({3,watch.eligible,watch.vacancies()-t.armour,m.wanted[Kit]});
    if(auto kits=purchase(player,t,Kit,need,purse);kits.quantity)return kits;
  }
  // A settled town may carry one reserve kit before it can afford a
  // barracks. Honour the player's stock goal and the trader's purse.
  // A real cart must bring it home before anyone can use it.
  if(w.householdVictory&&m.goal[Kit]&&m.wanted[Kit]&&!t.armour&&!t.watch.guards&&!t.watch.archers&&
     int(t.adults.size())>=8&&side.stock[0]>=2*int(t.adults.size())&&w.count(player,Kind::Farm)&&
     !w.count(player,Kind::Forge,false)&&!w.count(player,Kind::Barracks,false)&&
     std::ranges::none_of(t.adults,[&](const Resident& worker){
       return military(w.objects[worker.id].kind)||worker.agreement.kit||
              (worker.agreement.active()&&worker.job==Job::Trade&&worker.agreement.good==Kit);
     })){
    if(auto kit=purchase(player,t,Kit,1,purse);kit.quantity)return kit;
  }
  // A town with a forge can still lose its supply of fuel or ore. Fill
  // actual watch vacancies from finite, paid equipment before asking the
  // same smith to work with empty hands.
  if((side.stock[1]<2 || side.ore<4) && m.wanted[Kit] && w.count(player,Kind::Forge) &&
      (t.war.mobilising() || t.war.declarations || t.raidTick>=0 || t.leader.defenceOrder())){
    auto watch=t.watchReport(w,player);
    int need=std::min({3,watch.eligible,watch.vacancies()-t.armour,m.wanted[Kit]});
    if(auto kits=purchase(player,t,Kit,need,purse);kits.quantity)return kits;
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
  auto q=shipment(u.owner,t,r);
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
  u.tradePartner=q.partner;
  r.workplace=destination;
  // Start the journey allowance when the cart leaves the market. A far
  // trading partner on a large map can be more than a day's walk away.
  const int seconds=15+int(std::ceil(distance(u.p,w.objects[destination].p)));
  a.due=std::max(a.due,w.tick+std::min(3*day,tickRate*seconds));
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
  if(!w.approach(u,w.objects[r.workplace],drive::tradeReach))return;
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
