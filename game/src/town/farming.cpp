#include "community.hpp"
#include "rts/field_rows.hpp"

namespace battle::rts {
using enum Resource;

CropInfo cropInfo(Resource g){
  switch(g){
    case Wheat:return {38,30,8};
    case Barley:return {29,24,7};
    case Peas:return {22,18,6};
    default:return {};
  }
}
Resource Community::seedFor(const TownView& t,const Field& field)const{
  if(!field.empty()||field.sower)return Count;
  if(field.plan!=Count)return t.granary[field.plan]>0?field.plan:Count;
  Resource choice=Count;
  int best=-1000000;
  for(int i=0;i<3;i++){
    auto g=crops[(field.harvests+i)%3];
    if(!t.granary[g])continue;
    int score=t.market.wanted[g]*3-t.granary[g]+t.market.price[g]+(i==0?9:0);
    if(score>best){choice=g;best=score;}
  }
  return choice;
}
namespace {
// A normal batch uses four measures and a log. In a fuel shortage a cook
// can use the stalks and husks from two additional measures of the crop.
// The extra measures burn up and never produce additional meals.
constexpr int batch(bool timber){return timber?4:6;}
}
Resource Community::cookFrom(const TownView& t,bool timber)const{
  Resource choice=Count;
  int best=0;
  for(auto g:crops){
    // Retain at least the last seed for sowing. A crop is a physical
    // ingredient in the recipe, not a second count of finished meals.
    int spare=t.granary[g]-batch(timber);
    if(spare>best){choice=g;best=spare;}
  }
  return choice;
}

TradeRequest Community::grainRelief(int player,const TownView& t,int purse)const{
  const auto& side=w.sides[player];
  const auto& m=t.market;
  const int missing=t.war.demand[warIndex(Food)].shortage();
  if(purse<=0||!missing||side.stock[0]>=int(t.adults.size())||
     !w.valid(side.base)||!w.objects[side.base].complete()||
     std::ranges::none_of(t.families,[](const Family& f){return f.hunger>0;}))return {};
  // A crop must still be cooked. Prefer a finished meal and never send
  // another relief cart while one is on the way.
  if(purchase(player,t,Food,missing,purse).quantity)return {};
  bool cook=false;
  for(const auto& r:t.adults){
    const auto& a=r.agreement;
    if(r.job==Job::Trade&&a.active()&&(a.good==Food||crop(a.good)))return {};
    const auto& u=w.objects[r.id];
    if(u.kind==Kind::Worker&&!u.controlled()&&r.manualUntil<=w.tick&&r.freeUntil<=w.tick&&
       (r.choice==Job::Cook||r.choice==Job::Auto))cook=true;
  }
  const bool timber=side.stock[1]>fieldReserve(player,t);
  if(!cook||cookFrom(t,timber)!=Count)return {};
  // Compare cooked portions per coin, allowing for one retained seed.
  // Never count an ingredient as a meal before a cook finishes the job.
  const int measures=batch(timber);
  TradeRequest best;
  int yield=0,cost=1;
  for(auto g:crops){
    if(!m.wanted[g])continue;
    int portions=cropInfo(g).meals;
    int need=1+measures*((missing+portions-1)/portions)-t.granary[g];
    int minimum=1+measures-t.granary[g];
    auto lot=purchase(player,t,g,need,purse,minimum);
    if(!lot.quantity)continue;
    int meals=std::min(missing,(t.granary[g]+lot.quantity-1)/measures*portions);
    int price=lot.quantity*(lot.partner<0?post.quote(g,true):m.listings[lot.partner].price);
    if(meals*cost>yield*price){best=lot;yield=meals;cost=price;}
  }
  return best;
}
Resource Community::kitchen(int player,const TownView& t,bool& timber)const{
  const auto& stock=w.sides[player].stock;
  // Use stalks before spending a field's construction timber. When
  // less than a batch remains, a cook without enough stalks can take
  // one log to cook four measures and still keep the final seed.
  timber=stock[1]>0&&(stock[1]>fieldReserve(player,t)||
              (stock[0]<cropInfo(Wheat).meals&&cookFrom(t,false)==Count));
  return cookFrom(t,timber);
}
bool Community::prepareFood(Object& u,Job job,int site,Agreement& a){
  auto& t=towns[u.owner];
  if(job==Job::Sow){
    auto g=seedFor(t,w.objects[site].field);
    if(g==Count)return false;
    a.good=g;a.quota=4*tickRate;
    a.craft.inputs[g]=1;
  }else{
    bool timber;
    auto g=kitchen(u.owner,t,timber);
    if(g==Count)return false;
    a.good=Food;a.quota=5*tickRate;
    a.craft.inputs[g]=batch(timber);
    a.craft.inputs[Wood]=timber?1:0;
  }
  return true;
}
void Community::sow(Resident& r,Object& u){
  auto& b=w.objects[r.workplace];
  auto& field=b.field;
  auto& a=r.agreement;
  if(b.kind!=Kind::Farm||b.owner!=u.owner||field.sower!=r.id||!field.empty()){cancel(r,u);return;}
  // Traverse the two prepared strips. Stop on each strip to broadcast
  // the seed. Never credit time spent walking to a field as work.
  int station=std::min(3,4*a.progress/a.quota);
  Point at=FieldRows(b).at(station==1||station==2?.87f:-.87f,station<2?-.77f:.77f);
  if(!u.controlled()&&distance(u.p,at)>.48f){w.walk(u,at,.21f);return;}
  u.angle=wrap(b.angle+(station<2?0:pi));
  if(++a.progress>=a.quota)settle(r,u,true);
}
void Community::endFood(Resident& r,Object& u,bool success){
  auto& t=towns[u.owner];auto& side=w.sides[u.owner];
  auto& a=r.agreement;
  if(!success)for(auto g:goods)t.balance(side,g)+=a.craft.inputs[g];
  if(r.job==Job::Sow){
    auto& field=w.objects[r.workplace].field;
    if(field.sower==r.id)field.sower=0;
    if(!success)return;
    field.planted=a.good;field.sown=w.tick;
    field.ready=w.tick+cropInfo(a.good).seconds*tickRate;
    field.shareResident=a.share?r.id:0;
    field.shareFamily=a.share?t.families[r.family].id:0;
    ++t.sowings;
    t.log(w.tick,r,Entry::Sown,a.good,1);
  }else if(success){
    for(auto g:crops)if(a.craft.inputs[g]){
      int meals=cropInfo(g).meals;
      side.stock[0]+=meals-int(a.share);
      countGoal(u.owner,TownGoal::Food,meals-int(a.share));
      t.mealsCooked+=meals;
      t.log(w.tick,r,Entry::Cooked,Food,meals);
      if(a.share){
        ++t.families[r.family].pantry;
        t.log(w.tick,r,Entry::Rations,Food,1);
      }
    }
  }
}
void Community::paySower(Object& plot){
  // Only a real cut honours the deferred payment. A lost or unworked
  // field earns nothing. Harvesters already took their own unit.
  auto& field=plot.field;
  int resident=field.shareResident,family=field.shareFamily;
  field.shareResident=field.shareFamily=0;
  if(plot.amount<=0||!plot.alive()||!field.mature(w.tick))return;
  auto& t=towns[plot.owner];
  if(auto* r=t.find(resident);r&&w.valid(resident)){
    ++r->possessions[field.planted];
    // A sower can already be on an unrelated contract at harvest.
    t.log(w.tick,{r->id,r->family},Entry::Gathered,field.planted,1);
  }else if(auto* heir=t.household(family)){
    int index=int(heir-t.families.data());
    ++t.families[index].inheritance[field.planted];
    t.log(w.tick,{0,index},Entry::Inherited,field.planted,1);
  }else return;
  --plot.amount;
}
void Community::growCrops(){
  for(int id:w.structures){
    auto& b=w.objects[id];
    if(b.kind!=Kind::Farm||!b.alive()||!b.complete()||b.field.empty()||b.field.ready!=w.tick)continue;
    b.amount=cropInfo(b.field.planted).yield;
    towns[b.owner].record(w.tick,Entry::Ripened,b.field.planted,b.amount);
  }
}
} // namespace battle::rts
