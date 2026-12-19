#include "ledger.hpp"

namespace battle::rts {
using namespace std::literals;
std::string_view name(Job job){
  return std::array{"Automatic"sv,"Builder"sv,"Food"sv,"Woodcutter"sv,"Quarry"sv,"Miner"sv,"Smith"sv,
    "Watch"sv,"Trader"sv,"Archer"sv,"Shepherd"sv,"Weaver"sv,"Tanner"sv,"Tailor"sv,"Planter"sv,"Cook"sv,"Fisher"sv,"Explore"sv}[int(job)];
}
std::string_view name(Pact pact){
  return std::array{"At rest"sv,"Personal"sv,"Town contract"sv,"Civic duty"sv,"Private order"sv}[int(pact)];
}
std::string_view name(Charter charter){
  return std::array{"Shared duty"sv,"Paid work"sv,"Common stores"sv}[int(charter)];
}
std::string_view name(Entry entry){
  return std::array{"Accepted job"sv,"Took civic duty"sv,"Own time"sv,"Kept produce"sv,"Delivered"sv,
    "Paid wage"sv,"Meal share"sv,"Released funds"sv,"Town bought"sv,"Town sold"sv,"Families traded"sv,
    "Built"sv,"Repaired"sv,"Forged"sv,"Equipped"sv,"Returned item"sv,"Exported"sv,"Imported"sv,
    "Lost in transit"sv,"Inherited"sv,"Explored"sv,"Family hired"sv,"Family supplied"sv,"Listed"sv,"Withdrew lot"sv,
    "Dispatched"sv,"Consumed"sv,"Project spent"sv,"Sheared"sv,"Wove cloth"sv,"Made dye"sv,
    "Tanned"sv,"Tailored"sv,"Fitting"sv,"Lamb born"sv,"Hide collected"sv,"Reclaimed"sv,"Sown"sv,"Harvest ready"sv,"Prepared meals"sv,
    "Allocated"sv,"Stored at home"sv,"Took from home"sv,"Changed garment"sv,"Salvaged"sv,"Market tax"sv,
    "March supplies"sv,"Seized by raiders"sv,"Brought home"sv,"Peace terms"sv,"Terms refunded"sv,
    "Bonus held"sv,"Bonus returned"sv,"Job bonus"sv,"Income tax"sv,"Town fine"sv,
    "Goal reward"sv,"Extra shift"sv,"Refused work"sv,"Duty pardoned"sv,"Donated"sv,"Paid tuition"sv,
    "Case pardoned"sv,"Debt repaid"sv,"Exiled"sv,"Took rations"sv,"Debt incurred"sv,
    "Met a neighbour"sv,"Bought abroad"sv,"Moved away"sv,"Settled here"sv,"March pay owed"sv,"Skiff launched"sv,"Landed fish"sv,"Shaped by hand"sv}[int(entry)];
}
int& TownView::balance(Realm& side,Resource g){
  if(g==Resource::Ore)return side.ore;
  if(armament(g)||improvised(g))return armoury[g];
  if(ingredient(g))return granary[g];
  if(g>=Resource::Wool)return textiles.stock[g];
  return side.stock[int(g)];
}
int TownView::balance(const Realm& side,Resource g)const{
  if(g==Resource::Ore)return side.ore;
  if(armament(g)||improvised(g))return armoury[g];
  if(ingredient(g))return granary[g];
  if(g>=Resource::Wool)return textiles.stock[g];
  return side.stock[int(g)];
}
std::string_view name(Allocation mode){
  return std::array{"Collect town goods"sv,"Bring supplies home"sv,"Store at home"sv,"Collect from chest"sv,
    "Sell at market"sv,"Buy at market"sv,"Stock household"sv,"Change at home"sv,"Try on new clothes"sv,"Shop for home"sv,"Supply a neighbour"sv,"Collect loan"sv,"Return loan"sv,"Buy for home"sv,"Stand down"sv,"No visit"sv}[int(mode)];
}
int TownView::reservedSpace(int house)const{
  int n=0;
  for(auto& r:adults)if(r.visit.house==house&&r.visit.reservesRoom())n+=r.visit.quantity;
  return n;
}
const HouseChest* TownView::chest(int house)const{
  auto it=std::ranges::lower_bound(homes,house,{},&HouseChest::house);
  return it!=homes.end()&&it->house==house?&*it:nullptr;
}
HouseChest* TownView::chest(int house){
  auto it=std::ranges::lower_bound(homes,house,{},&HouseChest::house);
  return it!=homes.end()&&it->house==house?&*it:nullptr;
}
const Resident* TownView::find(int id)const{
  const auto it=std::ranges::lower_bound(adults,id,{},&Resident::id);
  return it!=adults.end()&&it->id==id?&*it:nullptr;
}
const Family* TownView::household(int id)const{
  auto it=std::ranges::lower_bound(families,id,{},&Family::id);
  return it!=families.end()&&it->id==id?&*it:nullptr;
}
void TownView::record(int tick,Entry reason,Resource good,int quantity,int coins){
  if(history.size()>=historyLimit)history.pop_front();
  history.push_back({tick,0,0,0,reason,good,quantity,coins});
}
void TownView::log(int tick,const Resident& r,Entry reason,Resource good,int quantity,int coins,int otherFamily){
  if(history.size()>=historyLimit)history.pop_front();
  bool contract=reason!=Entry::Sold&&reason!=Entry::Purchased&&reason!=Entry::Barter&&reason!=Entry::Inherited&&
                reason!=Entry::Consumed&&(reason!=Entry::Rations||r.agreement.pact==Pact::Service);
  history.push_back({tick,contract?r.agreement.ticket:0,r.id,families[r.family].id,reason,good,quantity,coins,otherFamily});
}
int Exchange::quote(Resource good,bool buying)const{
  constexpr Inventory base{{1,1,2,0,3,12,1,3,3,4,3,1,1,1,7,9,6,5,8,14,20,2,2,1}};
  constexpr Inventory target{{160,160,120,0,72,12,48,36,16,28,16,60,60,48,10,8,10,9,8,5,3,32,0,0}};
  int depth=target[good];
  int price=base[good]+(stock[good]<depth/2?2:stock[good]<depth?1:0);
  if(stock[good]>depth*2)price=std::max(1,price-1);
  return price+(buying?1:0);
}
} // namespace battle::rts
