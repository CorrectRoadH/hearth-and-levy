#include "community.hpp"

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
Resource Community::cookFrom(const TownView& t)const{
  Resource choice=Count;
  int best=0;
  for(auto g:crops){
    // Retain at least the last seed for sowing. A crop is a physical
    // ingredient in the recipe, not a second count of finished meals.
    int spare=t.granary[g]-4;
    if(spare>best){choice=g;best=spare;}
  }
  return choice;
}
bool Community::prepareFood(Object& u,Job job,int site,Agreement& a){
  auto& t=towns[u.owner];
  if(job==Job::Sow){
    auto g=seedFor(t,w.objects[site].field);
    if(g==Count)return false;
    a.good=g;a.quota=4*tickRate;
    a.craft.inputs[g]=1;
  }else{
    auto g=cookFrom(t);
    if(g==Count||w.sides[u.owner].stock[1]<1)return false;
    a.good=Food;a.quota=5*tickRate;
    a.craft.inputs[g]=4;a.craft.inputs[Wood]=1;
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
  Point at=b.p+Point{station==1||station==2?.87f:-.87f,station<2?-.77f:.77f};
  if(!u.controlled()&&distance(u.p,at)>.48f){w.walk(u,at,.21f);return;}
  u.angle=station<2?0:pi;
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
    ++t.sowings;
    t.log(w.tick,r,Entry::Sown,a.good,1);
  }else if(success){
    for(auto g:crops)if(a.craft.inputs[g]){
      int meals=cropInfo(g).meals;
      side.stock[0]+=meals;
      t.mealsCooked+=meals;
      t.log(w.tick,r,Entry::Cooked,Food,meals);
    }
  }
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
