#include "community.hpp"

namespace battle::rts {
using enum Resource;

// A chest belongs to a physical dwelling. Estate goods belong to the family,
// even while they are waiting for a new home or a child to reach adulthood.
void Community::salvage(TownView& t,Family& f){
  auto* box=t.chest(f.house);
  if(box&&box->family==f.id){
    for(auto g:goods)if(int n=box->stock[g]){
      f.inheritance[g]+=n;
      box->stock[g]=0;
      t.record(w.tick,Entry::Salvaged,g,n);
    }
    box->family=0;
  }
  f.house=0;
}

void Community::housing(int player,TownView& t){
  // IDs are monotonic. New buildings append in order, even if the
  // smaller cottage next door was finished before an older manor.
  for(int id:w.structures){
    const auto& home=w.objects[id];
    if(!residence(home.kind)||home.owner!=player||!home.alive()||!home.complete())continue;
    auto slot=std::ranges::lower_bound(t.homes,id,{},&HouseChest::house);
    if(slot==t.homes.end()||slot->house!=id)t.homes.insert(slot,HouseChest{id});
  }
  auto capacity=[&](int id){return id?householdSize(w.objects[id].kind):0;};
  for(auto& family:t.families){
    if(family.house)continue;
    auto first=std::ranges::find(t.homes,0,&HouseChest::family);
    if(first==t.homes.end())break;
    first->family=family.id;
    family.house=first->house;
    // An errand started at camp may overlap the first house assignment.
    // Keep its original collection point and reservations. A new fitting
    // can now happen at home if the buyer has not entered the shop yet.
    for(auto& r:t.adults){
      auto& v=r.visit;
      if(&t.families[r.family]!=&family||!v.active()||v.house)continue;
      v.house=family.house;
      if(v.action==Allocation::Fitting&&v.insideSince<0)v.destination=family.house;
    }
  }
  // Occupied houses always take priority. A family can move into a
  // newly built, larger home without throwing away its stored items.
  for(auto& vacancy:t.homes){
    if(vacancy.family)continue;
    Family* candidate=nullptr;
    int best=-1;
    for(auto& f:t.families){
      if(!f.house||capacity(f.house)>=capacity(vacancy.house)||std::ranges::any_of(t.adults,[&](const Resident& r){
        return r.visit.buyer==f.id||(t.families[r.family].id==f.id&&(r.visit.active()||r.fitting));
      }))continue;
      const auto* box=t.chest(f.house);
      int fullness=box?50*box->used()/chestLimit(w.objects[f.house].kind):0;
      int score=int(f.children.size())*30+std::min(60,f.coins)+fullness;
      if(score>best){best=score;candidate=&f;}
    }
    if(!candidate)continue;
    auto* old=t.chest(candidate->house);
    if(!old||old->family!=candidate->id)continue;
    vacancy.family=candidate->id;
    std::swap(vacancy.stock,old->stock);
    old->family=0;
    candidate->house=vacancy.house;
  }
}

std::string Community::allocate(int player,const Command& c){
  auto& t=towns[player];
  auto& side=w.sides[player];
  const bool direct=c.ids.size()==3;
  if((!direct&&c.ids.size()!=2)||!w.valid(c.ids[0]))return "Choose a resident and their household.";
  auto it=std::ranges::lower_bound(t.adults,c.ids[0],{},&Resident::id);
  if(it==t.adults.end()||it->id!=c.ids[0]||w.objects[it->id].owner!=player)
    return "Choose one of your own residents.";
  auto& r=*it;auto& f=t.families[r.family];
  if(f.house!=c.ids[1])return "This resident has moved. Select their current home.";
  auto* box=t.chest(f.house);
  if(f.house&&(!box||box->family!=f.id||!w.valid(f.house)||w.objects[f.house].owner!=player))
    return "This home is no longer available.";

  if(r.trip.active()||(!direct&&r.directed))return "Stand down or recall this resident first.";
  if(r.post.duty==Duty::Expedition)return "Wait until this resident returns from the expedition.";
  if(r.visit.active()||r.fitting)return "This resident is already waiting for an item.";
  auto& actor=w.objects[r.id];
  auto& pilot=controllers[player];
  int counter=0;
  if(direct){
    // In-person transfers include the site the player saw. Never reinterpret
    // a late button press as an instruction to start walking there.
    counter=c.ids[2];
    if(!attended(r,actor,counter))
      return "Stand at the counter or door and face it.";
  }
  auto transfer=[&](Visit visit){
    if(!direct){beginVisit(r,actor,visit);return;}
    if(visit.action==Allocation::Sell)visit.levy=t.market.office.tax(visit.good,visit.payment);
    r.visit=visit;
    finishVisit(r,actor,true);
    pilot.nextTransfer=w.tick+4;
    feedback(actor,Result::Exchanged);
  };
  if(c.verb==Verb::SwapGarment){
    if(!box||c.target||c.value>=people::garmentCount||!c.serial||r.fitting||
       (direct&&counter!=f.house))
      return "Choose a garment in your home after the fitting.";
    auto slot=people::Slot(c.value);
    auto body=people::bodyFor(w.personSeed(r.id));
    auto& item=f.spare(slot,body);
    if(item.serial!=c.serial||!item.style.fits(body)||item.condition<1)
      return "Choose an available garment of the right cut.";
    Visit change{Allocation::Change,f.house,f.house};
    change.slot=slot;
    change.garment=item;
    item={};
    transfer(change);
    return {};
  }
  if(c.value>=int(Hat)||!merchandise(Resource(c.value))||c.target>=int(Allocation::Change)||
     c.rate<1||c.rate>108)return "Choose up to 108 goods.";
  const Resource g=Resource(c.value);
  int n=c.rate;
  int& carried=r.possessions[g];
  int& publicStock=t.balance(side,g);
  auto mode=Allocation(c.target);
  int price=t.market.price[g],total=n*price;
  if((mode==Allocation::Deposit||mode==Allocation::ProvisionHome||mode==Allocation::Withdraw||
      mode==Allocation::StockPantry)&&!box)return "This household needs a home first.";
  if((mode==Allocation::Deposit||mode==Allocation::ProvisionHome)&&
      box->used()+t.reservedSpace(f.house)+n>chestLimit(w.objects[f.house].kind))return "The house needs more storage space.";
  if((mode==Allocation::Deposit||mode==Allocation::Sell)&&carried<n)return "The resident has too few items.";
  if((mode==Allocation::Grant||mode==Allocation::ProvisionHome||mode==Allocation::Buy)&&publicStock<n)
    return "The town no longer has enough in storage.";
  if((mode==Allocation::Withdraw||mode==Allocation::StockPantry)&&box->stock[g]<n)
    return "Too few left in that chest.";
  if((mode==Allocation::Buy||mode==Allocation::Sell)&&(!w.count(player,Kind::Market)||price<1))
    return "Trade requires an operating market.";
  int target=f.house;
  if(mode==Allocation::Grant||mode==Allocation::ProvisionHome)target=side.base;
  if(mode==Allocation::Buy||mode==Allocation::Sell)target=w.nearest(player,w.objects[r.id].p,Kind::Market);
  if(direct){
    const Kind here=w.objects[counter].kind;
    bool household=mode==Allocation::Deposit||mode==Allocation::Withdraw||mode==Allocation::StockPantry;
    bool trade=mode==Allocation::Buy||mode==Allocation::Sell;
    if(n!=1||!((household&&counter==f.house)||(trade&&here==Kind::Market)||
               (mode==Allocation::Grant&&store(here))))return "Choose a single item available here.";
    target=counter;
  }
  if(!w.valid(target)||!w.objects[target].complete())return "Finish the collection point first.";
  Visit v{mode,f.house,target};
  v.good=g;v.quantity=n;
  switch(mode){
    case Allocation::Grant:case Allocation::ProvisionHome:publicStock-=n;break;
    case Allocation::Deposit:carried-=n;break;
    case Allocation::StockPantry:
      if(g!=Food&&g!=Wood)return "Only meals and firewood go into household supplies.";
      [[fallthrough]];
    case Allocation::Withdraw:box->stock[g]-=n;break;
    case Allocation::Sell:{
      if(side.stock[3]-total<t.market.goal[Gold]||n>t.market.wanted[g])
        return "Choose a quantity within town demand and treasury reserves.";
      carried-=n;side.stock[3]-=total;v.payment=total;break;
    }
    case Allocation::Buy:
      if(f.coins-total<(g==Food?0:4))return "Keep enough coins for household meals.";
      publicStock-=n;f.coins-=total;v.payment=total;break;
    default:return "Unknown allocation.";
  }
  transfer(v);
  prices(player,t,nextProject(player,t));
  return {};
}
} // namespace battle::rts
