#include "community.hpp"

namespace battle::rts {
using enum Resource;

// A listing is a physical lot at the seller's market. The seller's entry
// is authoritative. A discovered trading partner sees only a public quote.
void Community::withdraw(int player){
  auto& t=towns[player];
  auto& offer=t.market.listings[player];
  if(!offer.serial)return;
  t.balance(w.sides[player],offer.good)+=offer.quantity;
  t.record(w.tick,Entry::Withdrawn,offer.good,offer.quantity);
  offer={};
}
void Community::listings(){
  for(int seller=0;seller<players;++seller){
    auto& offer=towns[seller].market.listings[seller];
    if(offer.serial&&!w.valid(offer.market))withdraw(seller);
    for(int buyer=0;buyer<players;++buyer)if(buyer!=seller){
      auto& m=towns[buyer].market;
      const bool embargo=towns[buyer].war.incoming[seller].tick || towns[seller].war.incoming[buyer].tick;
      // Established Frontier towns advertise sale lots at the common post.
      // Only the quote is public. Sight and military intelligence are unchanged.
      const bool known=!embargo&&offer.serial&&
        (w.truce(buyer,seller)||w.config.map==Map::Frontier||w.sight[buyer].at(w.objects[offer.market].p));
      m.listings[seller]=known?offer:Offer{};
      if(m.request.partner==seller&&m.request.serial!=m.listings[seller].serial)
        m.request={};
    }
  }
}
std::string Community::marketOrder(int player,const Command& c){
  auto& t=towns[player];
  auto& side=w.sides[player];
  auto& m=t.market;
  if(c.ids.size()!=1||!w.valid(c.ids[0]))return "Select your own market.";
  const auto& b=w.objects[c.ids[0]];
  if(b.owner!=player||b.kind!=Kind::Market||!b.complete())return "Select your own completed market.";
  auto& own=m.listings[player];
  if(c.verb==Verb::Withdraw){
    if(!own.serial||own.serial!=c.target)return "That lot is no longer available.";
    withdraw(player);listings();
    return {};
  }
  if(c.verb==Verb::Cancel){
    if(!m.request.quantity)return "No shipment waiting.";
    m.request={};
    return {};
  }
  if(c.verb==Verb::TakeOffer){
    if(m.request.quantity)return "A shipment is already waiting.";
    if(c.value==player||c.value>=players)return "Choose another town.";
    const auto& o=m.listings[c.value];
    if(!o.serial||o.serial!=c.target||!w.valid(o.market))return "The seller has changed that offer.";
    if(side.stock[3]<o.price*o.quantity)return "Not enough coins for that lot.";
    m.request={o.good,o.quantity,true,c.value,o.serial};
    return {};
  }
  if(c.value>=int(Resource::Count)||!merchandise(Resource(c.value))||!c.target||c.target>side.cartLoad())
    return "Choose 1 to "+std::to_string(side.cartLoad())+" units of one trade good.";
  Resource good=Resource(c.value);
  if(c.verb==Verb::Offer){
    if(own.serial)return "Withdraw your previous listing first.";
    if(c.rate<1||c.rate>25||m.nextOffer>65535)return "Ask 1 to 25 coins per unit.";
    if(t.balance(side,good)<c.target)return "This lot exceeds public stores.";
    t.balance(side,good)-=c.target;
    own={good,m.nextOffer++,b.id,c.target,c.rate};
    t.record(w.tick,Entry::Listed,good,c.target,c.rate*c.target);
    listings();
    return {};
  }
  if(m.request.quantity)return "A shipment is waiting for a trader.";
  m.request={good,c.target,c.verb==Verb::Buy};
  return {};
}
void Community::unlock(const Agreement& a){
  if(a.stage==Delivery::Import){
    if(a.partner<0)post.stock[a.good]+=a.quota;
    else{
      auto& seller=towns[a.partner];
      seller.balance(w.sides[a.partner],a.good)+=a.quota;
      seller.record(w.tick,Entry::Withdrawn,a.good,a.quota);
    }
  }
  if(a.stage==Delivery::Export)post.stock[Gold]+=a.price*a.quota;
}
} // namespace battle::rts
