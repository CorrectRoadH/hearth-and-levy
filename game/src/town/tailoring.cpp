#include "community.hpp"
#include "handwork.hpp"

namespace battle::rts {
namespace {
using enum Resource;
using Wear=people::Slot;

using people::Pattern;
using people::Quality;
using people::Style;

Style taste(uint32_t seed,Wear slot,bool raider){
  bool woman=people::femaleBody(seed);
  auto rnd=hash(seed*3149u+int(slot)*97u);
  auto cut=uint8_t((rnd>>4)%people::cutCount);
  if(slot==Wear::Shirt&&woman&&(rnd&1))cut=uint8_t(1+(rnd/91)%2);
  if(slot==Wear::Legs&&woman&&rnd%4==0)cut=2;
  if(slot==Wear::Hat&&woman&&rnd%3==1)cut=2;
  auto tone=slot==Wear::Boots?people::Dye::Umber:people::Dye((rnd/109)%int(people::Dye::Count));
  auto pattern=Pattern((rnd/199)%int(Pattern::Count));
  if(!woman&&(slot==Wear::Legs||slot==Wear::Hat)){
    tone=std::array{people::Dye::Umber,people::Dye::Woad,people::Dye::Sage,people::Dye::Umber}[(rnd/127)%4];
    if(slot==Wear::Legs&&rnd%5)pattern=Pattern::Solid;
  }
  if(raider){
    // A preference, not a free dye. Replacements go through the tailor
    // and can fall back to plain cloth when a family needs the money.
    using people::Dye;
    if(slot==Wear::Shirt){
      tone=std::array{Dye::Ochre,Dye::Madder,Dye::Sage,Dye::Ochre,Dye::Umber}[(rnd/127)%5];
      pattern=rnd%3?Pattern::Checks:Pattern::Stripes;
    }else if(slot==Wear::Hat){
      tone=rnd%2?Dye::Madder:Dye::Umber;
      cut=uint8_t(woman?2:1);
    }else if(slot==Wear::Legs){
      tone=rnd%4?Dye::Umber:Dye::Sage;
      if(!woman)cut=2;
    }else{
      tone=Dye::Umber;
      cut=2;
    }
  }
  return {Quality::Sturdy,pattern,tone,cut,people::bodyFor(seed)};
}
int count(const Inventory& items){
  int total=0;for(int n:items.amounts)total+=n;return total;
}
Family& client(TownView& t,int id){
  return *std::ranges::lower_bound(t.families,id,{},&Family::id);
}
Resident& wearer(TownView& t,int id){
  return *std::ranges::lower_bound(t.adults,id,{},&Resident::id);
}
}
Inventory recipe(const Request& order){
  Inventory cost;
  if(!order.active())return cost;
  auto slot=order.slot;
  auto& s=order.style;
  bool boots=slot==Wear::Boots;
  int quality=int(s.tier);
  if(boots)cost[Leather]=1+quality+(s.cut==2);
  else{
    cost[Cloth]=(slot==Wear::Hat?1:2)+quality+(s.cut==2&&slot!=Wear::Hat);
    if(quality==2&&slot==Wear::Legs)cost[Leather]=1;
  }
  bool natural=s.dye==people::Dye::Flax||s.dye==people::Dye::Umber;
  cost[Resource::Dye]=(!natural)+(s.pattern!=Pattern::Solid)+(s.pattern==Pattern::Embroidery);
  return cost;
}
int priceOf(const TownView& t,const Request& order){
  auto inputs=recipe(order);
  if(!order.active())return 0;
  int total=2+2*int(order.style.tier);
  for(auto g:goods)total+=inputs[g]*std::max(1,t.market.price[g]);
  return total;
}
void Community::equip(TownView& t,Resident& r,Object& u){
  uint32_t seed=w.personSeed(u.id);
  for(int i=0;i<people::garmentCount;++i){
    auto slot=Wear(i);
    auto& item=r.clothes[i];
    auto choice=hash(seed*73u+i*571u);
    auto& spare=t.families[r.family].spare(slot,people::bodyFor(seed));
    if(w.tick&&spare.serial&&spare.style.fits(people::bodyFor(seed))){
      item=spare;spare={};
      t.log(w.tick,r,Entry::Inherited,garment(slot),1);
    }else{
      item.style=taste(seed,slot,w.config.slots[u.owner].raiders());
      item.serial=t.textiles.nextItem++;
      item.style.tier=w.tick?Quality::Plain:Quality(choice%6==0?2:choice%3==0?1:0);
      item.condition=w.tick?25:35+int(choice%66);
      if(item.style.tier==Quality::Plain&&choice%2==0)item.style.pattern=Pattern::Solid;
      if(w.tick){item.style.pattern=Pattern::Solid;item.style.dye=people::Dye::Flax;}
    }
    u.outfit[slot]=item.style;
  }
}
void Community::clothingNeeds(int,TownView& t){
  auto& shop=t.textiles;
  shop.materials={};shop.demand={};shop.tiers={};shop.customers={};
  for(auto& r:t.adults){
    auto& u=w.objects[r.id];
    auto& f=t.families[r.family];
    Request best=r.preferenceOrder;
    int priority=best.active()?10000:0;
    int budget=std::max(0,f.coins-std::max(f.policy.savings,int(f.children.size()+2)*t.foodPrice));
    r.budget=budget;
    for(int i=0;i<people::garmentCount;++i){
      auto& item=r.clothes[i];
      auto slot=Wear(i);
      if(w.tick&&w.tick%(day/8)==0){
        int wear=1+(!u.inside&&u.order.task!=Task::Idle)+(slot==Wear::Boots&&u.velocity.sq()>.3f)+
                 (slot==Wear::Shirt&&(r.job==Job::Build||r.job==Job::Ore));
        wear=std::max(1,wear-int(item.style.tier));
        item.condition=std::max(0,item.condition-wear);
      }
      auto target=taste(w.personSeed(r.id),slot,w.config.slots[u.owner].raiders());
      target.tier=budget>=36?Quality::Fine:budget>=15?Quality::Sturdy:Quality::Plain;
      bool need=item.condition<=32;
      bool better=target.tier>item.style.tier&&item.condition<76&&f.house&&!f.hunger;
      if((!need&&!better)||r.fitting||r.visit.changing())continue;
      int rank=need?200-item.condition+(slot==Wear::Boots?3:0):80-item.condition;
      if(rank<=priority)continue;
      Request want{slot,target};
      // A worn garment can be replaced in undyed cloth if the preferred
      // colour or trim would put the household below its meal reserve.
      if(priceOf(t,want)>budget&&need){
        want.style.tier=Quality::Plain;want.style.pattern=Pattern::Solid;
        want.style.dye=slot==Wear::Boots?people::Dye::Umber:people::Dye::Flax;
      }
      if(!need&&priceOf(t,want)>budget)continue;
      best=want;priority=rank;
    }
    if(r.fitting||r.visit.changing())continue;
    r.want=best;
    if(!best.active())continue;
    ++shop.customers[int(best.style.fit)];++shop.demand[int(best.slot)];++shop.tiers[int(best.style.tier)];
    auto material=recipe(best);
    for(auto g:goods)shop.materials[g]+=material[g];
  }
  auto& stock=shop.stock;
  shop.materials[Wool]+=std::max(0,shop.materials[Cloth]-stock[Cloth]+1)/2*3;
  shop.materials[Hide]+=std::max(0,shop.materials[Leather]-stock[Leather]+2)/3;
  // Bounded stocks let several households save up without committing
  // the entire wood or food budget to premium orders.
  for(auto g:goods)shop.materials[g]=std::min(shop.materials[g],24);
}
// Quote the same funded fitting for the first-person prompt and the
// host's reservation. An absent buyer cannot spend the same purse twice.
Fabrication fittingOrder(const World& w,const TownView& t,int player,int maker){
  Fabrication task;
  if(!t.market.open)return task;
  int score=-1;
  for(const auto& buyer:t.adults){
    if(buyer.post.duty==Duty::Expedition||!buyer.want.active()||
       buyer.directed||buyer.trip.active()||buyer.fitting||buyer.visit.active()||!buyer.want.style.fits(people::bodyFor(w.personSeed(buyer.id))))continue;
    const auto& f=t.families[buyer.family];
    if(w.objects[buyer.id].controlled()){
      // A player can place an order for delivery without being sent back
      // to the house. Ordinary NPC wants still wait for control to end.
      if(!buyer.commissionLimit||buyer.id==maker||!w.valid(f.house)||
         f.spares[int(buyer.want.slot)+people::garmentCount*int(buyer.want.style.fit)].serial)continue;
    }
    int price=priceOf(t,buyer.want);
    if(buyer.commissionLimit&&price>buyer.commissionLimit)continue;
    if(f.coins<price||price>buyer.budget||f.hunger>1)continue;
    auto materials=recipe(buyer.want);
    if(std::ranges::any_of(goods,[&](Resource g){return t.balance(w.sides[player],g)<materials[g];}))continue;
    int rank=(buyer.preferenceOrder.active()?500:0)+110-buyer.clothes[int(buyer.want.slot)].condition;
    if(rank<=score)continue;
    score=rank;
    task.wearer=buyer.id;task.item=buyer.want;task.customer=f.id;task.price=price;
    task.inputs=materials;
  }
  return task;
}
bool Community::prepare(Resident&,Object& u,Job j,int site,Agreement& a){
  auto& t=towns[u.owner];
  auto& side=w.sides[u.owner];
  auto& task=a.craft;
  auto& cost=task.inputs;
  auto available=[&](const Inventory& request){
    for(auto g:goods)if(t.balance(side,g)<request[g])return false;
    return true;
  };
  if(j==Job::Shepherd){
    int selected=u.controlled()?focusAt(w,u,u.angle,u.lookPitch).animal:0;
    for(auto& animal:w.sheep){
      if(u.controlled()&&animal.id!=selected)continue;
      if(animal.owner!=u.owner||animal.pen!=site||animal.yard!=Sheep::Yard::Graze||
         animal.fleece<100||animal.shearer||
         distance(animal.p,w.objects[site].p)>=w.objects[site].radius())continue;
      task.animal=animal.id;break;
    }
    if(!task.animal)return false;
    a.quota=4*tickRate;a.good=Wool;
  }else if(j==Job::Weave){
    a.good=loomProduct(side,t);
    if(a.good==Cloth)cost[Wool]=3;
    else if(a.good==Resource::Dye){cost[Food]=2;cost[Wood]=1;}
    else return false;
  }else if(j==Job::Tan){
    a.good=Leather;cost[Hide]=1;cost[Wood]=1;
  }else if(j==Job::Tailor){
    task=fittingOrder(w,t,u.owner,u.id);
    if(!task.wearer)return false;
    a.good=garment(task.item.slot);
    a.quota=(4+2*int(task.item.style.tier)+count(cost)/3)*tickRate;
  }
  return available(cost);
}
void Community::startCraft(Resident& r,Object& u){
  auto& t=towns[u.owner];
  auto& a=r.agreement;
  auto& craft=a.craft;
  for(auto g:goods)t.balance(w.sides[u.owner],g)-=craft.inputs[g];
  if(craft.animal)for(auto& animal:w.sheep)if(animal.id==craft.animal)animal.shearer=r.id;
  if(craft.wearer){
    auto& buyer=wearer(t,craft.wearer);
    auto& f=client(t,craft.customer);
    f.coins-=craft.price;f.clothingHeld+=craft.price;
    buyer.fitting=a.ticket;
    t.log(w.tick,r,Entry::Ordered,a.good,1,craft.price,f.id);
  }
}
void Community::endCraft(Resident& r,Object& u,bool success){
  auto& t=towns[u.owner];auto& side=w.sides[u.owner];
  auto& a=r.agreement;auto& craft=a.craft;
  if(!success)for(auto g:goods)t.balance(side,g)+=craft.inputs[g];
  if(craft.animal){
    for(auto& animal:w.sheep)if(animal.id==craft.animal)animal.shearer=0;
    return;
  }
  if(craft.wearer){
    auto& buyer=wearer(t,craft.wearer);
    auto& f=client(t,craft.customer);
    buyer.fitting=0;
    f.clothingHeld-=craft.price;
    if(!success){
      f.coins+=craft.price;
      t.log(w.tick,r,Entry::Refunded,a.good,0,craft.price,f.id);
      return;
    }
    auto slot=craft.item.slot;
    Item item{craft.item.style,t.textiles.nextItem++,100,r.id};
    auto& spare=f.spare(slot,craft.item.style.fit);
    if(w.objects[buyer.id].controlled()&&buyer.commissionLimit&&!spare.serial){
      // The wardrobe holds the exact finished piece. The buyer still has
      // to go to the house and change before the visible outfit changes.
      spare=item;
    }else{
      auto& v=buyer.visit;
      v={Allocation::Fitting,f.house,f.house?f.house:r.workplace,w.tick+day};
      v.slot=slot;
      v.garment=item;
      buyer.manualUntil=0;
    }
    buyer.commissionLimit=0;
    side.stock[3]+=craft.price;
    ++t.textiles.made;
    buyer.want=buyer.preferenceOrder={};
    t.log(w.tick,r,Entry::Tailored,a.good,1,craft.price,f.id);
  }else if(success){
    int n=a.good==Cloth?2:3;
    t.textiles.stock[a.good]+=n;
    t.log(w.tick,r,a.good==Cloth?Entry::Woven:a.good==Leather?Entry::Tanned:Entry::Dyed,a.good,n);
  }
}
} // namespace battle::rts
