#include "community.hpp"

namespace battle::rts {
namespace {
using enum Resource;
int keep(const Family& f,Resource good){
  if(good==Food)return f.hunger?6:3;
  if(good==Wood)return 1;
  if(good==Kit)return 1;
  return 0;
}
int surplus(const TownView& t,const Resident& r,Resource good,int tick){
  if(tick<r.tradeAfter)return 0;
  if(r.visit.active()&&r.visit.good==good)return 0;
  return std::max(0,r.possessions[good]-keep(t.families[r.family],good));
}
}
void Community::prices(int player,TownView& t,Kind next){
  const auto& side=w.sides[player];
  auto& m=t.market;
  m.open=w.count(player,Kind::Market)>0;
  Inventory target=m.goal,privateOffer,arriving;
  int mouths=int(t.adults.size()),alarm=0,empty=0;
  m.household={};
  for(int i=0;i<int(t.families.size());i++){
    auto& f=t.families[i];
    int meals=-f.pantry+int(f.children.size()),fuel=f.house?fuelCost(w.objects[f.house].kind)-f.firewood:0;
    if(auto* box=t.chest(f.house)){meals-=box->stock[Food];fuel-=box->stock[Wood];}
    for(auto& r:t.adults){
      if(r.family==i){meals+=1-r.possessions[Food];fuel-=r.possessions[Wood];}
      if(r.agreement.client==f.id){
        if(r.agreement.good==Food)meals-=r.agreement.quota;
        if(r.agreement.good==Wood)fuel-=r.agreement.quota;
      }
    }
    m.household[Food]+=std::max(0,meals);
    m.household[Wood]+=std::max(0,fuel);
  }
  for(auto& f:t.families){
    mouths+=int(f.children.size());
    if(f.memory>25)++alarm;
    if(!f.pantry)++empty;
  }
  for(auto& r:t.adults){
    auto& a=r.agreement;
    if(a.publicWork()){
      if(harvest(r.job)||a.stage==Delivery::Import)arriving[a.good]+=a.stage==Delivery::Returning?a.progress:a.quota;
      if(r.job==Job::Trade&&a.stage==Delivery::Returning){
        auto& u=w.objects[r.id];
        if(u.cargo!=Gold)arriving[u.cargo]+=u.load;
      }
      if(r.job==Job::Smith)++arriving[Kit];
      if(r.job==Job::Cook)for(auto g:crops)if(a.craft.inputs[g])arriving[Food]+=cropInfo(g).meals;
      if(textileJob(r.job)&&r.job!=Job::Tailor)
        arriving[a.good]+=a.good==Wool?4:a.good==Cloth?2:3;
    }
    if(r.visit.action==Allocation::Sell)arriving[r.visit.good]+=r.visit.quantity;
    if(m.open)for(auto g:goods)privateOffer[g]+=surplus(t,r,g,w.tick);
  }
  // A building already on the map has already paid for its timber and
  // stone. Only the next unfunded project contributes a shortage.
  if(next!=Kind::Count){
    auto& cost=spec(next).cost;
    target[Wood]=std::max(target[Wood],cost[1]+18);
    target[Stone]=std::max(target[Stone],cost[2]);
  }
  target[Food]=std::max(target[Food],mouths*3+empty*3);
  for(auto g:crops)target[g]=std::max(target[g],4+std::max(0,target[Food]-side.stock[0])/6);
  target[Kit]=std::max(target[Kit],std::min(24,alarm+t.bonus[int(Job::Watch)]+t.bonus[int(Job::Archer)]));
  int kits=std::max(0,target[Kit]-t.armour-arriving[Kit]);
  target[Ore]=std::max(target[Ore],kits*4);
  target[Wood]+=kits*2;
  for(auto g:goods)target[g]=std::max(target[g],t.textiles.materials[g]);
  if(!t.market.request.buy&&t.market.request.quantity){
    auto offer=t.market.request;
    target[offer.good]=std::max(target[offer.good],offer.quantity);
  }
  constexpr Inventory base{{1,1,2,0,3,10,1,2,2,3,1,1,1,1}};
  for(auto g:goods){
    int stock=t.balance(side,g);
    int available=stock+arriving[g];
    m.wanted[g]=std::max(0,target[g]-available);
    m.offered[g]=privateOffer[g]+std::max(0,stock-target[g]);
    int supply=available+privateOffer[g];
    int price=base[g], buyers=target[g]+m.household[g];
    if(supply*2<buyers)price+=2;
    else if(supply<buyers)++price;
    else if(supply>2*buyers)price=std::max(1,price-1);
    m.price[g]=price;
    m.postBuy[g]=post.quote(g,true);
    m.postSell[g]=post.quote(g,false);
  }
  t.foodPrice=m.price[Food];
}
void Community::marketDay(int player,TownView& t){
  // Match people before a town purchase. A private purchase changes two
  // household purses and never credits the treasury or the public stores.
  auto& side=w.sides[player];
  auto& m=t.market;
  if(!m.open||t.adults.empty())return;
  int start=(w.tick/(tickRate*5))%int(t.adults.size());
  for(int i=0;i<int(t.adults.size());i++){
    auto& buyer=t.adults[(i+start)%t.adults.size()];
    auto& f=t.families[buyer.family];
    for(auto g:{Food,Wood,Kit}){
      if(g==Kit&&(f.memory<=25||buyer.personalKit||military(w.objects[buyer.id].kind)))continue;
      if(g!=Kit&&f.held)continue;
      auto* chest=t.chest(f.house);
      int stored=chest?chest->stock[g]:0;
      int need=g==Food?std::max(0,3-f.pantry-buyer.possessions[Food]-stored):
               g==Wood?(f.house&&f.coins>6?std::max(0,fuelCost(w.objects[f.house].kind)-f.firewood-buyer.possessions[Wood]-stored):0):
               std::max(0,1-buyer.possessions[Kit]-stored);
      if(!need)continue;
      int price=m.price[g];
      int budget=std::max(0,f.coins-(g==Food?0:4));
      int count=std::min(need,budget/price);
      if(!count)continue;
      for(auto& seller:t.adults){
        if(buyer.family==seller.family)continue;
        int units=std::min(count,surplus(t,seller,g,w.tick));
        if(!units)continue;
        auto& sf=t.families[seller.family];
        int total=price*units;
        seller.possessions[g]-=units;buyer.possessions[g]+=units;
        f.coins-=total;sf.coins+=total;
        t.log(w.tick,seller,Entry::Barter,g,units,total,f.id);
        count-=units;
        if(!count)break;
      }
      // Leave a working reserve for the watch and the forge. Families
      // with raid memories can purchase surplus kits for their own use.
      if(g==Food||!count)continue;
      int protect=g==Kit?std::max(1,t.bonus[int(Job::Watch)]+t.bonus[int(Job::Archer)]):m.goal[Wood];
      int units=std::min(count,t.balance(side,g)-protect);
      if(units<=0)continue;
      int total=units*price;
      t.balance(side,g)-=units;buyer.possessions[g]+=units;
      side.stock[3]+=total;f.coins-=total;
      t.log(w.tick,buyer,Entry::Sold,g,units,total);
    }
  }
  // The town can bid for personal surplus only up to its shortfall and
  // remaining appropriation. No public project can spend a resident's bag.
  Inventory outstanding=m.wanted;
  for(int i=0;i<int(t.adults.size());i++){
    auto& seller=t.adults[(i+start)%t.adults.size()];
    for(auto g:goods){
      int price=m.price[g];
      int money=std::max(0,side.stock[3]-m.goal[Gold]);
      int units=std::min({surplus(t,seller,g,w.tick),outstanding[g],money/price,6});
      if(units<=0)continue;
      int total=price*units;
      outstanding[g]-=units;
      seller.possessions[g]-=units;t.balance(side,g)+=units;
      side.stock[3]-=total;t.families[seller.family].coins+=total;
      t.log(w.tick,seller,Entry::Purchased,g,units,total);
    }
  }
}
bool Community::commission(Resident& r,Object& u){
  auto& t=towns[u.owner];
  if(!t.market.open||t.families.size()<2||t.families[r.family].hunger)return false;
  for(auto g:{Food,Wood}){
    if(!t.market.household[g])continue;
    for(int i=0;i<int(t.families.size());++i){
      auto& client=t.families[i];
      if(r.family==i||!client.house||client.held||client.coins<t.market.price[g]+(g==Wood?4:0))continue;
      int need=g==Food?int(client.children.size())-client.pantry:fuelCost(w.objects[client.house].kind)-client.firewood;
      if(auto* box=t.chest(client.house))need-=box->stock[g];
      for(auto& other:t.adults)if(other.family==i)
        need+=(g==Food?1:0)-other.possessions[g];
      if(need<=0)continue;
      auto job=gathering(g);
      int from=wildSource(u.owner,u.p,job,client.memory>25?14:28);
      if(from&&accept(r,u,job,from,true,client.id))return true;
    }
  }
  return false;
}
void Community::feed(int player,TownView& t){
  auto& side=w.sides[player];
  std::vector<int> mouths(t.families.size());
  std::vector<int> first(t.families.size(),-1);
  for(int i=0;i<int(t.adults.size());i++){
    auto& r=t.adults[i];
    ++mouths[r.family];
    if(first[r.family]<0)first[r.family]=i;
  }
  for(int i=0;i<int(t.families.size());++i){
    auto& f=t.families[i];
    int count=mouths[i]+int(f.children.size());
    if(!count)continue;
    // A meal or firewood comes from the family's private stores first.
    int heat=f.house&&w.tick%day==0?fuelCost(w.objects[f.house].kind):0;
    int fuel=std::min(f.firewood,heat);
    heat-=fuel;f.firewood-=fuel;
    if(auto* box=t.chest(f.house)){
      int amount=std::min(box->stock[Food],std::max(0,2*count-f.pantry));
      box->stock[Food]-=amount;f.pantry+=amount;
      fuel=std::min(heat,box->stock[Wood]);
      box->stock[Wood]-=fuel;heat-=fuel;
    }
    for(auto& person:t.adults)if(person.family==i){
      int amount=std::min(person.possessions[Food],std::max(0,2*count-f.pantry));
      person.possessions[Food]-=amount;f.pantry+=amount;
      fuel=std::min(heat,person.possessions[Wood]);
      person.possessions[Wood]-=fuel;heat-=fuel;
    }
    if(f.house&&w.tick%day==0){
      int consumed=fuelCost(w.objects[f.house].kind)-heat;
      if(first[i]>=0&&consumed)t.log(w.tick,t.adults[first[i]],Entry::Consumed,Wood,consumed);
    }
    int wanted=std::max(0,2*count-f.pantry);
    int price=t.market.open?t.foodPrice:0;
    int bought=std::min({wanted,side.stock[0],price?f.coins/price:wanted});
    f.pantry+=bought;side.stock[0]-=bought;
    f.coins-=bought*price;side.stock[3]+=bought*price;
    if(bought&&first[i]>=0)t.log(w.tick,t.adults[first[i]],price?Entry::Sold:Entry::Rations,Food,bought,bought*price);
    if(t.charter==Charter::Commons&&f.pantry<count){
      int aid=std::min(side.stock[0],count-f.pantry);
      side.stock[0]-=aid;f.pantry+=aid;
      if(aid&&first[i]>=0)t.log(w.tick,t.adults[first[i]],Entry::Rations,Food,aid);
    }
    f.hunger=std::clamp(f.hunger+(f.pantry<count?1:-1),0,8);
    if(first[i]>=0)t.log(w.tick,t.adults[first[i]],Entry::Consumed,Food,std::min(f.pantry,count));
    f.pantry=std::max(0,f.pantry-count);
  }
}
} // namespace battle::rts
