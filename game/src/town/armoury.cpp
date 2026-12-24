#include "armoury.hpp"
#include "community.hpp"

namespace battle::rts {
using enum Resource;
bool ArmsRecipe::possible(const Realm& side,const TownView& t,int timber)const{
  auto& shop=t.textiles.stock;
  return timber>=wood&&side.ore>=ore&&shop[Hide]>=hide&&shop[Cloth]>=cloth&&shop[Leather]>=leather;
}
void ArmsRecipe::materials(Inventory& bag,int scale)const{
  bag[Wood]+=wood*scale;bag[Ore]+=ore*scale;bag[Hide]+=hide*scale;
  bag[Cloth]+=cloth*scale;bag[Leather]+=leather*scale;
}
const ArmsRecipe* armRecipe(Resource g){
  for(auto& item:forgeList)if(item.good==g)return &item;
  return nullptr;
}
void foundingArms(const World& w,TownView& t){
  // A founding party brings its own hunting bow and an heirloom blade.
  // These belong to two residents and never count as town stock.
  auto hunter=std::ranges::find_if(t.adults,[&](const Resident& r){
    return w.objects[r.id].kind==Kind::Worker&&jobAllowed(Job::Archer,w.personSeed(r.id));
  });
  if(hunter!=t.adults.end()){
    ++hunter->possessions[Resource::Bow];
    ++hunter->possessions[Resource::HideCoat];
  }
  auto escort=std::ranges::find_if(t.adults,[&](const Resident& r){
    return w.objects[r.id].kind==Kind::Worker&&!r.possessions[Resource::Bow]&&
           (hunter==t.adults.end()||r.family!=hunter->family);
  });
  if(escort!=t.adults.end())++escort->possessions[Resource::Sword];
}
Resource serviceWeapon(const Resident& r,Job job){
  if(job==Job::Archer)return Bow;
  if(r.fieldRole==FieldRole::Spear)return WarSpear;
  if(r.fieldRole==FieldRole::Sword)return Sword;
  return r.possessions[WarSpear]||r.equipped.pieces.weapon==WarSpear?WarSpear:Sword;
}
bool canEquip(people::Body body,Resource g){
  if(protective(g)||g==Shield)return people::canWearArmour(body);
  if(g==Bow||g==WarSpear)return people::canUseTwoHandedWeapon(body);
  return g==Sword||improvised(g);
}
namespace {
bool onHand(const TownView& t,const Resident& r,Resource g){
  return r.equipped.pieces.has(g)||r.possessions[g]>0||t.armoury[g]>0;
}
Resource trainingWeapon(const TownView& t,const Resident& r,Job job){
  auto selected=serviceWeapon(r,job);
  if(!onHand(t,r,selected)&&job==Job::Watch&&r.fieldRole==FieldRole::None)
    selected=selected==Sword?WarSpear:Sword;
  return selected;
}
void remove(EquipmentIssue& q,Resource g){
  if(weapon(g))q.pieces.weapon=Count;
  else if(protective(g))q.pieces.coat=Count;
  else q.pieces.shield=false;
  q.borrowed&=uint8_t(~EquipmentIssue::slot(g));
}
void add(EquipmentIssue& q,Resource g,bool loan){
  if(weapon(g))q.pieces.weapon=g;
  else if(protective(g))q.pieces.coat=g;
  else if(g==Shield)q.pieces.shield=true;
  if(loan)q.borrowed|=EquipmentIssue::slot(g);
}
}
bool canTrain(const TownView& t,const Resident& r,Job job){
  const Resource item=trainingWeapon(t,r,job),held=r.equipped.pieces.weapon;
  if((held!=Count&&held!=item)||(r.equipped.pieces.shield&&item!=Sword))return false;
  return onHand(t,r,item);
}
EquipmentIssue trainingDraw(const TownView& t,const Resident& r,Job job){
  if(!canTrain(t,r,job))return {};
  auto draw=r.equipped;
  const Resource item=trainingWeapon(t,r,job);
  if(draw.pieces.weapon==Count)add(draw,item,!r.possessions[item]);
  if(item==Sword&&!draw.pieces.shield&&onHand(t,r,Shield))add(draw,Shield,!r.possessions[Shield]);
  // Residents bring their own protection. Better town stock stays free
  // for a recruit who cannot afford to own any.
  if(draw.pieces.coat==Count){
    for(auto* bag:{&r.possessions,&t.armoury}){
      for(Resource g:{Plate,Mail,Gambeson,HideCoat}){
        if((*bag)[g]>0){add(draw,g,bag==&t.armoury);break;}
      }
      if(draw.pieces.coat!=Count)break;
    }
  }
  return draw;
}
void reserveIssue(TownView& t,Resident& r,const EquipmentIssue& issue,int direction){
  for(auto g:militaryGoods)if(issue.pieces.has(g)&&!r.equipped.pieces.has(g))
    (issue.loan(g)?t.armoury:r.possessions)[g]+=direction;
}
void applyEquipment(TownView& t,Resident& r,Object& u,const EquipmentIssue& draw,int tick){
  for(auto g:militaryGoods)if(draw.pieces.has(g)&&!r.equipped.pieces.has(g))
    t.log(tick,r,Entry::Equipped,g,1);
  r.equipped=draw;
  u.arms=draw.pieces;
}
void returnEquipment(TownView& t,Resident& r,Object& u,int tick){
  for(auto g:militaryGoods)if(r.equipped.pieces.has(g)){
    ++(r.equipped.loan(g)?t.armoury:r.possessions)[g];
    t.log(tick,r,Entry::Returned,g,1);
  }
  if(Resource g=u.arms.weapon;improvised(g)){
    const int n=g==Pebble?u.stones:1;
    r.possessions[g]+=n;
    if(n)t.log(tick,r,Entry::Returned,g,n);
  }
  r.equipped={};
  u.arms={};
  u.stones=0;
  u.loosedStone=false;
}
void wearOwn(TownView& t,Resident& r,Object& u,uint32_t seed,int tick){
  auto draw=r.equipped;
  // A call to arms never draws from the public rack. Keep any weapon
  // already in hand and give eligible militia their own ranged or pole arm.
  if(u.levy&&draw.pieces.weapon==Count&&r.fieldRole!=FieldRole::Scout){
    for(auto weapon:{Bow,WarSpear})if(r.possessions[weapon]&&canEquip(people::bodyFor(seed),weapon)){
      add(draw,weapon,false);
      break;
    }
  }
  if(draw.pieces.weapon==Count&&r.possessions[Sword])add(draw,Sword,false);
  if(draw.pieces.weapon==Sword&&!draw.pieces.shield&&r.possessions[Shield]&&
      canEquip(people::bodyFor(seed),Shield))add(draw,Shield,false);
  if(draw.pieces.coat==Count&&people::canWearArmour(people::bodyFor(seed))&&r.fieldRole!=FieldRole::Scout){
    for(auto g:{Plate,Mail,Gambeson,HideCoat})if(r.possessions[g]){add(draw,g,false);break;}
  }
  if(u.levy&&draw.pieces.weapon==Count&&r.fieldRole==FieldRole::Levy){
    for(auto g:{Stick,Pebble}){
      int n=std::min(r.possessions[g],g==Stick?1:stonePouch);
      if(!n)continue;
      r.possessions[g]-=n;
      if(g==Pebble)u.stones=uint8_t(n);
      add(draw,g,false);
      t.log(tick,r,Entry::Equipped,g,n);
      break;
    }
  }
  reserveIssue(t,r,draw,-1);
  applyEquipment(t,r,u,draw,tick);
}

Resource forgeOrder(const TownView& t,const Realm& side,int timber,bool forced){
  int best=0;
  Resource chosen=Count;
  for(auto& recipe:forgeList){
    Resource g=recipe.good;
    if(!recipe.possible(side,t,timber))continue;
    int need=t.market.wanted[g];
    for(const auto& r:t.adults){
      if(r.job==Job::Smith&&r.agreement.active()&&r.agreement.good==g)--need;
      if(r.equipping&&!irregular(r.fieldRole)&&serviceWeapon(r,r.fieldRole==FieldRole::Archer?Job::Archer:Job::Watch)==g&&
         !r.agreement.training()&&!r.possessions[g]&&!t.armoury[g])need+=12;
    }
    if(g==Bow&&t.watch.archers>0&&!t.armoury[g]&&need>0)need+=4;
    int score=need>0?need*8+(weapon(g)?5:0):0;
    if(score>best){best=score;chosen=g;}
  }
  if(chosen==Count&&forced&&forgeList[0].possible(side,t,timber))return Sword;
  return chosen;
}
void orderMaterials(const TownView& t,Inventory& target,const Inventory& arriving){
  Inventory needed;
  for(auto& recipe:forgeList){
    auto g=recipe.good;
    recipe.materials(needed,std::max(0,target[g]-t.armoury[g]-arriving[g]));
  }
  for(auto g:{Ore,Hide,Leather,Cloth})target[g]=std::max(target[g],needed[g]);
  target[Wood]+=needed[Wood];
}

// Price and inventory are quoted at the order, held outside both balances
// during the walk, and settled exactly once over the counter.
std::string Community::ordnance(int player,const Command& c){
  if(c.value>=int(Ordnance::Count)||c.target>=int(Resource::Count)||!armament(Resource(c.target)))
    return "Choose an individual weapon, shield or coat.";
  auto mode=Ordnance(c.value);
  auto g=Resource(c.target);
  auto& t=towns[player];
  if(mode==Ordnance::Commission){
    if(!c.ids.empty()||c.rate<0||c.rate>32)return "Set a stock target from 0 to 32.";
    t.market.goal[g]=c.rate;
    prices(player,t,nextProject(player,t));
    return {};
  }
  auto* person=c.ids.size()==1?t.find(c.ids.front()):nullptr;
  if(!person||!w.valid(person->id)||w.objects[person->id].owner!=player)
    return "Select one of your own residents.";
  auto& r=*person;
  auto& u=w.objects[r.id];
  auto& family=t.families[r.family];
  if(r.trip.active()||r.visit.active()||r.fitting||r.equipping||u.controlled()||t.committed(r)||u.enemy||
     r.agreement.training()||r.post.duty==Duty::Expedition)
    return "Finish the current errand, training or battle first.";
  bool lending=mode==Ordnance::Borrow, returning=mode==Ordnance::Return;
  bool purchase=mode==Ordnance::Purchase||mode==Ordnance::Household;
  auto& equipped=r.equipped;
  auto change=equipped;
  if(!purchase){
    if(c.rate)return "Equipment changes have no sale price.";
    if(lending||mode==Ordnance::Equip){
      if(!canEquip(people::bodyFor(w.personSeed(r.id)),g))return "This resident cannot use that item.";
      if((weapon(g)&&equipped.pieces.weapon!=Count)||(protective(g)&&equipped.pieces.coat!=Count)||
         (g==Shield&&equipped.pieces.shield))return "Return or put away the current item first.";
      if(weapon(g)&&military(u.kind))return "Choose a new fighting role from Orders.";
      if((lending?t.armoury:r.possessions)[g]<1)return "This item is no longer available.";
      add(change,g,lending);
      if(!change.valid())return "Use a sword before adding a shield. Bows and spears need both hands.";
    }else{
      if(!equipped.pieces.has(g)||equipped.loan(g)!=returning)return "Select an item with the right owner.";
      if(weapon(g)&&(military(u.kind)||equipped.pieces.shield))
        return "Stand the soldier down or put away the shield first.";
      remove(change,g);
    }
    if(!lending&&!returning){
      if(r.agreement.active()||u.load)return "Call this resident up or wait for the shift to end.";
      if(mode==Ordnance::Equip) --r.possessions[g];
      else{++r.possessions[g];t.log(w.tick,r,Entry::Returned,g,1);}
      applyEquipment(t,r,u,change,w.tick);
      return {};
    }
  }
  const int site=w.nearest(player,u.p,purchase?Kind::Market:Kind::Armoury);
  if(!site||!w.objects[site].complete())
    return purchase?"Open a market first.":"Build an armoury for individual loans.";
  Visit v{lending?Allocation::Borrow:returning?Allocation::Repay:
          mode==Ordnance::Household?Allocation::BuyHome:Allocation::Buy,family.house,site};
  v.quantity=1;v.good=g;
  if(purchase){
    const int price=t.market.price[g];
    if(price<1||price!=c.rate)return "The price changed. Review the market quote.";
    if(t.armoury[g]<1)return "No public stock remains.";
    if(mode==Ordnance::Household){
      auto* home=t.chest(family.house);
      if(!home||!w.valid(family.house)||home->used()+t.reservedSpace(family.house)>=chestLimit(w.objects[family.house].kind))
        return "A home with room in its chest is required.";
      if(family.coins<price+family.policy.savings)return "Protect the family's savings.";
      family.coins-=price;
    }else{
      if(r.pocket<price)return "This resident needs more personal savings.";
      r.pocket-=price;
      v.individual=true;
    }
    v.payment=price;
  }
  if(!returning)--t.armoury[g];
  beginVisit(r,u,v);
  prices(player,t,nextProject(player,t));
  return {};
}

void settleLoan(TownView& t,Resident& r,Object& u,const Visit& v,bool success,int tick){
  auto issue=r.equipped;
  const auto g=v.good;
  if(v.action==Allocation::Borrow){
    if(success&&!issue.pieces.has(g)){
      add(issue,g,true);
      if(issue.valid()&&canEquip(people::bodyFor(u.appearance),g)){
        applyEquipment(t,r,u,issue,tick);
        return;
      }
    }
    ++t.armoury[g];
    t.log(tick,r,Entry::Refunded,g,1);
  }else if(success&&issue.loan(g)){
    remove(issue,g);
    if(issue.valid()){
      ++t.armoury[g];
      applyEquipment(t,r,u,issue,tick);
      t.log(tick,r,Entry::Returned,g,1);
    }
  }
}
} // namespace battle::rts
