#include "community.hpp"

namespace battle::rts {
namespace {
using enum Kind;
bool canLeave(const TownView& t,const Resident& r){
  if(t.adults.size()<2||r.id==t.leader.resident||r.equipped.borrowed||r.trip.active()||
     r.fitting||r.visit.active()||r.post.duty==Duty::Expedition||r.post.site||t.committed(r))return false;
  return t.families[r.family].children.empty()||std::ranges::any_of(t.adults,[&](const Resident& other){
    return r.family==other.family&&r.id!=other.id;
  });
}
Bandits::Outlaw* memberById(Bandits::Band& band,int id){
  for(auto& m:band.people)if(m.person.id==id)return &m;
  return nullptr;
}

// The player can carry an item without being able to wield it. Nothing
// here draws from a house, the municipal rack or another band member.
std::string personalArms(TownView& life,Resident& r,Object& u,HeroOrder choice,int tick){
  using enum Resource;
  if(u.swing>=0||u.delay||u.load||u.stance!=Stance::Ready||r.fitting||r.equipping||
     r.equipped.borrowed||r.post.site||r.agreement.active()||u.levy||military(u.kind))
    return "Finish your duty or action before changing weapons.";
  auto& bag=r.possessions;
  const auto body=people::bodyFor(u.appearance);
  const auto current=u.arms.weapon;
  Resource next=Count;
  if(choice==HeroOrder::Weapon){
    constexpr Resource order[]{Count,Sword,WarSpear,Bow,Stick,Pebble};
    const auto start=std::ranges::find(order,current)-std::begin(order);
    for(size_t i=1;i<std::size(order);++i){
      const auto item=order[(start+i)%std::size(order)];
      if(item==Count||(bag[item]>0&&canEquip(body,item))){next=item;break;}
    }
    if(next==current)return "No other usable weapon in your bag.";
  }else{
    const bool club=choice==HeroOrder::Club;
    const Resource raw=club?Wood:Stone;
    next=club?Stick:Pebble;
    if(current==next||bag[next])return "You already have one. Cycle your weapons with G.";
    if(!bag[raw])return club?"Gather one timber for yourself.":"Gather one stone for yourself.";
    --bag[raw];
    bag[next]+=club?1:stonePouch;
    life.log(tick,r,Entry::Consumed,raw,1);
    life.log(tick,r,Entry::Shaped,next,club?1:stonePouch);
  }
  if(current!=Count){
    const int count=current==Pebble?u.stones:1;
    bag[current]+=count;
    life.log(tick,r,Entry::Returned,current,count);
  }
  if(u.arms.shield){++bag[Shield];life.log(tick,r,Entry::Returned,Shield,1);}
  u.stones=0;u.loosedStone=false;
  u.arms.shield=next==Sword&&bag[Shield]&&canEquip(body,Shield);
  if(u.arms.shield){--bag[Shield];life.log(tick,r,Entry::Equipped,Shield,1);}
  if(next!=Count){
    const int count=next==Pebble?std::min(bag[next],stonePouch):1;
    if(next==Pebble)u.stones=uint8_t(count);
    bag[next]-=count;
    life.log(tick,r,Entry::Equipped,next,count);
  }
  u.arms.weapon=next;
  r.equipped.pieces=u.arms;
  return {};
}
}

void Community::beginHeroes(){
  for(int seat=0;seat<players;++seat){
    if(!w.config.slots[seat].hero)continue;
    auto& t=towns[seat];
    Resident* first=nullptr;
    int best=-1;
    for(auto& person:t.adults){
      auto& u=w.objects[person.id];
      if(!w.valid(person.id)||u.kind!=Worker||u.afloat||u.load||!canLeave(t,person))continue;
      // Prefer the founding escort. A developed settlement may instead
      // offer a craftsperson without a military background.
      int score=8*int(person.possessions[Resource::Sword]>0)+4*int(u.active())+
                2*int(!person.agreement.active())+int(!person.possessions[Resource::Bow]);
      if(score>best){best=score;first=&person;}
    }
    if(!first)continue;
    auto& u=w.objects[first->id];
    if(first->agreement.active())interruptDuty(t,*first,u);
    t.hero.resident=first->id;
    // Look along the main approach, out of the founding crowd.
    if(!w.tick){
      Point ahead=(w.sides[seat].capital*-1.f).unit();
      u.angle=u.lastAngle=steady::atan2(ahead.x,ahead.z);
    }
    wearOwn(t,*first,u,w.personSeed(u.id),w.tick);
    t.war.policy=WarPolicy::Delegate;
  }
}

// Membership, possessions and the body move together. A departing worker
// leaves the family purse and house behind. No new actor is constructed.
void Community::depart(int player,Resident& r){
  auto& t=towns[player];
  auto& u=w.objects[r.id];
  interruptDuty(t,r,u);
  if(military(u.kind)||u.levy)demobilise(r,u);
  r.directed=r.equipping=false;
  r.fieldRole=FieldRole::None;
  r.job=r.choice=Job::Auto;
  r.want=r.preferenceOrder={};
  r.commissionLimit=r.budget=0;
  wearOwn(t,r,u,w.personSeed(u.id),w.tick);
  t.log(w.tick,r,Entry::Departed,Resource::Gold,0,r.pocket);
  const auto index=&r-t.adults.data();
  Resident traveller=std::move(r);
  t.adults.erase(t.adults.begin()+index);
  outlaw(std::move(traveller));
  compactHouseholds(t);
  prices(player,t,nextProject(player,t));
  pollFamilies(t);
}

std::string Community::heroOrder(int player,const Command& c){
  if(!w.config.slots[player].hero||!c.ids.empty()||c.value<0||c.value>=int(HeroOrder::Count))
    return "Choose Hero mode in the lobby.";
  auto& life=playerView(player);
  auto& hero=life.hero;
  const int id=hero.resident;
  if(!w.valid(id)||c.target!=id||life.control.resident!=id)return "Take control of your hero first.";
  auto& u=w.objects[id];
  if(!u.active()||!u.controlled()||u.afloat)return "Step outside first.";
  const auto order=HeroOrder(c.value);
  auto& band=bands.groups[player];
  if(order>=HeroOrder::Weapon){
    auto& controller=controllers[player];
    if(w.tick<controller.nextTransfer)return "Finish changing equipment.";
    auto* member=hero.outlaw?memberById(band,id):nullptr;
    auto* r=hero.outlaw?(member?&member->person:nullptr):life.find(id);
    if(!r)return "Your hero is unavailable.";
    if(hero.outlaw)r->family=0;
    auto error=personalArms(life,*r,u,order,w.tick);
    if(error.empty()){
      controller.nextTransfer=w.tick+(order==HeroOrder::Weapon?5:tickRate);
      refreshHeroes();
    }
    return error;
  }
  if(order==HeroOrder::Leave){
    if(hero.outlaw)return "You already lead a band.";
    auto* person=life.find(id);
    if(!person||!canLeave(life,*person)||u.load||u.swing>=0||u.stance==Stance::Work||
       u.stance==Stance::WindUp||person->agreement.active())
      return "Finish your shift, return loans and leave your household in safe hands.";
    auto view=std::make_unique<TownView>();
    view->hero.resident=id;
    view->hero.outlaw=true;
    view->control=life.control;
    auto& record=view->families.emplace_back();
    record.id=1;record.coins=record.pantry=0;
    view->nextFamily=2;
    life.control={};life.counter={};life.hero={};
    depart(player,*person);
    controllers[player].sowUntil=0;
    camps[player]=std::move(view);
    w.ledBands[player]=true;
    w.issue(u,{});
    u.pose(Stance::Ready,w.tick);
    u.order.passage=-1;
    band.people.back().arrived=true;
    band.nextRaid=band.returnBy=0;
    // A faction change has to revoke the old town's visibility immediately.
    w.vision();
    refreshHeroes();
    return {};
  }
  if(!hero.outlaw)return "Leave town before forming a band.";
  auto* leader=memberById(band,id);
  if(!leader)return "Your band has dispersed.";
  auto& bag=leader->person.possessions;
  if(order==HeroOrder::Camp){
    if(w.valid(band.camp))return "Your camp is already standing.";
    if(band.camp) return "Wait for the band to regroup after losing its camp.";
    const int timber=spec(Camp).cost[1];
    if(bag[Resource::Wood]<timber)return "Gather four timber from trees first.";
    for(int i=0;i<players;++i)if(w.config.slots[i].active()&&w.nearTown(i,u.p))
      return "Find a clearing outside town, at least 29 m from its centre.";
    auto site=campSite(u,u.p-drive::forward(u.angle)*5.f);
    if(!site)return "Find open ground away from roads, water and buildings.";
    const int camp=w.spawn(Camp,players+player,*site,false);
    if(!camp)return "There is no room for a camp.";
    bag[Resource::Wood]-=timber;
    band.camp=camp;
    band.site=*site;
    auto& b=w.objects[camp];
    b.angle=b.lastAngle=steady::atan2(-steady::sin(controllers[player].yaw),-steady::cos(controllers[player].yaw));
    w.sides[players+player].capital=*site;
    w.sides[players+player].base=camp;
    refreshHeroes();
    return {};
  }
  const bool built=w.valid(band.camp)&&w.objects[band.camp].complete();
  if(order==HeroOrder::Recruit){
    if(!built||distance(u.p,band.site)>spec(Camp).radius+2.f)return "Recruit at a completed camp.";
    if(band.people.size()>=8)return "The camp has no more beds.";
    if(band.loot[Resource::Food]<2)return "Store two portions of food at camp to offer board.";
    // Invite an actual willing, unencumbered adult from the home region.
    // Unhoused families, hunger and arrears matter. No teleport or clones.
    auto& town=towns[player];
    Resident* willing=nullptr;
    int best=0;
    if(town.adults.size()>4)for(auto& r:town.adults){
      const auto& m=w.objects[r.id];
      if(!m.active()||m.kind!=Worker||m.load||m.controlled()||m.afloat||m.levy||m.doorway||
         r.directed||m.enemy||r.post.duty!=Duty::None||!canLeave(town,r)||
         town.errand.resident==r.id||town.market.office.resident==r.id)continue;
      const auto& family=town.families[r.family];
      int interest=3*int(r.debt>0)+int(r.offences)+2*int(!family.house)+family.hunger+
                   int(family.civic.unhappy())+int(!r.pocket&&!r.earned);
      if(interest>best){best=interest;willing=&r;}
    }
    if(!willing)return "Nobody accepts the offer yet. Look for hungry or homeless families.";
    band.loot[Resource::Food]-=2;
    depart(player,*willing);
    auto& recruit=band.people.back();
    w.issue(w.objects[recruit.person.id],{Task::Move,0,band.site});
    w.objects[recruit.person.id].order.passage=int8_t(player);
    refreshHeroes();
    return {};
  }
  if(order==HeroOrder::Return&&!built)return "Finish a camp before calling the band home.";
  hero.order=order;
  hero.destination=order==HeroOrder::Return?band.site:order==HeroOrder::Advance?
        clampToMap(u.p+drive::forward(controllers[player].yaw)*24.f,1.f):u.p;
  band.returnBy=band.nextRaid=0;
  return {};
}

void Community::refreshHeroes(){
  for(int i=0;i<players;++i){
    if(!w.config.slots[i].hero)continue;
    auto& life=playerView(i);
    auto& hero=life.hero;
    if(!hero.outlaw){
      if(!w.valid(hero.resident))hero.resident=0;
      continue;
    }
    auto& band=bands.groups[i];
    if(!w.valid(hero.resident)||w.finished())relinquish(i);
    if(hero.resident&&!w.valid(hero.resident)){
      hero.resident=0;
      for(auto& candidate:band.people)if(w.valid(candidate.person.id)){
        hero.resident=candidate.person.id;
        candidate.arrived=true;
        auto& successor=w.objects[hero.resident];
        w.issue(successor,{Task::Guard,0,successor.p});
        successor.order.passage=-1;
        break;
      }
      if(!hero.resident)w.ledBands[i]=false;
    }
    hero.followers=std::max(0,w.sides[i+players].population-int(hero.resident!=0));
    hero.camp=w.valid(band.camp)?band.camp:0;
    hero.food=hero.camp?band.loot[Resource::Food]:0;
    hero.wood=hero.camp?band.loot[Resource::Wood]:0;
    hero.gold=hero.camp?band.loot[Resource::Gold]:0;
    if(!hero.camp){
      w.sides[players+i].base=0;
      if(hero.order==HeroOrder::Return)hero.order=HeroOrder::Follow;
    }
    if(auto* member=memberById(band,hero.resident)){
      // This is a read-only projection for the client. The only mutable bag
      // belongs to the person in Bandits, even while looking at the map.
      life.adults.resize(1);
      auto& r=life.adults[0];
      r=member->person;
      r.family=0;
      r.equipped.pieces=w.objects[r.id].arms;
      for(auto& item:r.clothes)life.textiles.nextItem=std::max(life.textiles.nextItem,item.serial+1);
    }else life.adults.clear();
  }
}
} // namespace battle::rts
