#include "community.hpp"

namespace battle::rts {
namespace {
using enum Resource;
constexpr int dressingTime=3*tickRate/2;

void ready(TownView& t,Resident& r,Object& u,Resource item,int count,int tick){
  r.equipped.pieces.weapon=u.arms.weapon=item;
  u.stones=item==Pebble?uint8_t(count):0;
  u.loosedStone=false;
  r.equipping=false;
  r.workplace=0;
  t.log(tick,r,Entry::Equipped,item,count);
}
}

// Bare hands need no building or paperwork. A field weapon is a private
// article. First try the owner's bag, then a real depot or a visible source.
// A single piece of rough stone splits into a pouch of six smaller missiles.
void Community::improvise(TownView& t,Resident& r,Object& u){
  if(!u.active()||!u.levy||u.controlled()||u.enemy||u.swing>=0)return;
  if(u.arms.weapon!=Count||r.fieldRole==FieldRole::Brawler){
    r.equipping=false;
    r.workplace=0;
    return;
  }
  const int player=u.owner;
  auto& side=w.sides[player];
  const bool club=r.fieldRole==FieldRole::Club;
  const Resource item=club?Stick:Pebble,raw=club?Wood:Stone;
  const int capacity=club?1:stonePouch;
  auto finish=[&](int n){
    w.issue(u,{Task::Guard,0,u.p});
    ready(t,r,u,item,n,w.tick);
    gatherAtFlag(u);
  };
  if(int n=std::min(capacity,r.possessions[item])){
    r.possessions[item]-=n;
    finish(n);
    return;
  }

  // Materials are never earmarked remotely. A depletion, change of orders
  // or death on the way therefore has nothing to duplicate or refund.
  const bool privateStock=r.possessions[raw]>0;
  int site=0;
  if(!privateStock){
    if(t.balance(side,item)||t.balance(side,raw))site=w.nearestStore(player,u.p);
    if(!site)site=wildSource(player,u.p,gathering(raw),34);
    if(!site){
      r.workplace=0;
      r.equipping=false;
      r.fieldRole=FieldRole::Brawler;
      w.issue(u,{Task::Guard,0,u.p});
      return;
    }
    auto& source=w.objects[site];
    if(!atStore(u,source)){
      if(u.order.task!=Task::Move||r.workplace!=site)
        w.issue(u,{Task::Move,0,source.p});
      r.since=w.tick;
      r.workplace=site;
      return;
    }
    if(u.order.task==Task::Move)w.issue(u,{Task::Guard,0,u.p});
    if(source.owner==player){
      auto& stock=t.balance(side,item);
      if(int n=std::min(stock,capacity)){
        stock-=n;
        t.log(w.tick,r,Entry::Allocated,item,n);
        finish(n);
        return;
      }
    }
  }
  if(r.workplace!=site){
    r.workplace=site;
    r.since=w.tick;
  }
  if(w.tick-r.since<dressingTime)return;
  if(privateStock)--r.possessions[raw];
  else if(w.objects[site].owner==player){
    --t.balance(side,raw);
    t.log(w.tick,r,Entry::Allocated,raw,1);
  }else{
    w.consumeUnit(w.objects[site]);
    t.log(w.tick,r,Entry::Gathered,raw,1);
  }
  t.log(w.tick,r,Entry::Materials,raw,1);
  t.log(w.tick,r,Entry::Shaped,item,capacity);
  finish(capacity);
}

// This is called at release, only after the host has accepted a trajectory.
// A feint, a blocked wind-up and an interrupted order never spend a stone.
void Community::spentStone(Object& u){
  if(!u.stones||u.arms.weapon!=Pebble)return;
  if(!--u.stones)u.arms.weapon=Count;
  if(bandit(u.owner)){
    for(auto& m:bands.groups[seatOf(u.owner)].people)
      if(m.person.id==u.id)m.person.equipped.pieces.weapon=u.arms.weapon;
    return;
  }
  if(u.owner<0||u.owner>=players)return;
  auto& t=towns[u.owner];
  if(auto* r=t.find(u.id)){
    r->equipped.pieces.weapon=u.arms.weapon;
    t.log(w.tick,*r,Entry::Consumed,Pebble,1);
  }
}
} // namespace battle::rts
