#include "community.hpp"
#include "perimeter.hpp"

namespace battle::rts {
using enum Kind;
namespace {
Point facing(const Object& post){
  return {steady::sin(post.angle),steady::cos(post.angle)};
}
// A full pantry can feed its own family even when the public bin has
// just sold its last meal. A rich family's surplus cannot feed a neighbour
// by assumption. Goods in transit are not yet available on either side.
bool supplied(const World& w,const TownView& town,int publicMeals,int portions){
  int mouths=int(town.adults.size());
  for(const auto& family:town.families)mouths+=int(family.children.size());
  if(publicMeals>=mouths*portions)return true;
  for(const auto& home:town.provisions(w)){
    publicMeals-=std::max(0,home.people*portions-home.meals.stored-home.meals.personal);
    if(publicMeals<0)return false;
  }
  return true;
}
} // namespace

int Community::raiseDefences(int player,const TownView& t,Kind priority){
  auto& line=outworks[player];
  const auto& side=w.sides[player];
  const auto& survey=perimeter(w.config);
  const District town(side.capital);
  const bool directed=t.leader.defenceOrder()||t.watch.guards||t.watch.archers||
                      t.market.office.atHome(TradePolicy::Defence);
  const bool alarm=std::ranges::any_of(t.families,[](const Family& f){return f.memory>25;});
  const bool strategic=directed||alarm||w.config.slots[player].delegated()||w.config.map==Map::Frontier;
  const bool extraMarket=priority==Market&&w.count(player,Market)>0;
  // The founding stores and the first gate always take precedence.
  // An established town under a directed watch can fund the next
  // section on one full meal, including food already in family homes.
  const bool campaign=t.leader.defenceOrder()&&line.entrance&&w.tick>=day;
  const bool growth=t.adults.size()>=24&&supplied(w,t,side.stock[0],campaign?1:2);
  // The household economy comes first. Unpaid walls never displace a
  // player's plan, an urgent farm or an order to train a depleted watch.
  if(!w.householdVictory||!t.plans.empty()||t.watch.alert(w.tick)||t.war.threatened()||
     ((priority==Farm||residence(priority))&&!growth)||(priority==Market&&!extraMarket)||
     w.tick-line.lastOrder<tickRate*(directed?4:8)||(!growth&&!supplied(w,t,side.stock[0],1))||
     (!strategic&&w.tick<day)||!w.count(player,Farm)||!w.count(player,Market)||
     !w.count(player,Town)||t.adults.size()<8)return 0;
  if(t.leader.reason==GoalReason::Directed&&t.leader.active()&&!directed&&!alarm)return 0;
  // Finish the funded section before extending the perimeter, even
  // if a separate crew is working on a house at the same time.
  auto unfinished=[&](int id){return w.valid(id)&&!w.objects[id].complete();};
  if(unfinished(line.entrance)||std::ranges::any_of(line.towers,unfinished))return 0;
  for(const auto& wing:line.wings)
    if(std::ranges::any_of(wing,unfinished))return 0;
  if(std::ranges::none_of(t.adults,[&](const Resident& r){
       const auto& u=w.objects[r.id];
       return u.kind==Worker&&u.alive()&&!u.controlled()&&r.manualUntil<=w.tick&&
              (r.choice==Job::Auto||r.choice==Job::Build);
     }))return 0;
  // A wish for new clothes can compete with a first stockade. An assigned
  // tailor, explicit clothing order or military workshop keeps its place.
  bool textile=priority==Pasture||priority==Weaver||priority==Tailor||priority==Tannery;
  bool requested=textile&&std::ranges::any_of(t.adults,[](const Resident& r){
    return r.preferenceOrder.active()||r.choice==Job::Shepherd||r.choice==Job::Weave||
           r.choice==Job::Tailor||r.choice==Job::Tan;
  });
  // A town explicitly mobilising for defence or raiding will secure
  // its first road before saving for another stall. Other towns keep
  // the full cost of that expansion in reserve.
  bool optional=!line.entrance&&((textile&&!requested)||
    (extraMarket&&(directed||w.config.slots[player].raiders())));
  // Hold the next civic bill, fuel for households and the actual training
  // queue. A standing sell order or a higher reserve is also a commitment.
  Stock keep=priority==Count||optional?Stock{}:spec(priority).cost;
  const auto watch=t.watchReport(w,player);
  int blades=std::max(0,std::min(watch.eligible,watch.guards.vacancies())-
                        t.armoury[Resource::Sword]-t.armoury[Resource::WarSpear]);
  int bows=std::max(0,std::min(watch.eligible,watch.archers.vacancies())-t.armoury[Resource::Bow]);
  keep[1]+=2*blades+bowTimber*bows+std::max(10,int(t.adults.size()+6)/7);
  for(auto good:{Resource::Wood,Resource::Stone}){
    auto& n=keep[int(good)];
    n+=t.market.household[good];
    if(t.market.goal[good]>MarketBook{}.goal[good])n=std::max(n,t.market.goal[good]);
    if(!t.market.request.buy&&t.market.request.good==good)n+=t.market.request.quantity;
  }
  int available=side.stock[1]-keep[1];
  if(available<spec(Palisade).cost[1])return 0;
  const auto funded=[&](int id){
    if(id)line.lastOrder=w.tick;
    return id;
  };

  if(!line.entrance){
    if(available<spec(Gate).cost[1]+6*spec(Palisade).cost[1])return 0;
    // Treat a hand-laid defensive line as the player's design.
    if(w.count(player,Gate,false)||w.count(player,Wall,false)||w.count(player,Palisade,false))return 0;
    // Survey both sides of the road before funding a gate. A temporary
    // obstruction postpones the contract instead of shifting the entire
    // wall into an already occupied street.
    const auto gate=survey.place(town,survey.entrance);
    if(!w.canPlace(player,Gate,gate.site)||!w.nav.straight(gate.site-town.forward*2.f,gate.site+town.forward*2.f))return 0;
    int span=0;
    for(int i=0;i<4&&available>=spec(Gate).cost[1]+2*(i+1)*spec(Palisade).cost[1];++i){
      if(!w.canPlace(player,Palisade,survey.place(town,survey.wing[0][i]).site)||
         !w.canPlace(player,Palisade,survey.place(town,survey.wing[1][i]).site))break;
      ++span;
    }
    if(span<3||w.objects.size()+2*span+1>maxObjects)return 0;
    line.entrance=wallSection(player,gate,0);
    if(!line.entrance)return 0;
    for(int i=0;i<span;++i)for(int flank:{0,1}){
      int id=wallSection(player,survey.place(town,survey.wing[flank][i]),0);
      if(!id)break;
      line.wings[flank].push_back(id);
    }
    w.notify(player,"The watch has marked a gate and palisade across the approach.",gate.site);
    return funded(line.entrance);
  }

  // Replace an actual breach at its old angle, with a fresh charge to
  // public stores. Never claim a household's wood or a newly occupied lot.
  auto replace=[&](int& id){
    if(!id||w.valid(id))return 0;
    const auto& old=w.objects[id];
    if(available<spec(old.kind).cost[1])return 0;
    int next=wallSection(player,{old.kind,old.p,right(facing(old))},0);
    if(next)id=next;
    return next;
  };
  if(auto next=replace(line.entrance))return funded(next);
  for(auto& wing:line.wings)for(auto& id:wing)
    if(auto next=replace(id))return funded(next);

  // After the first line is up, spend only surplus beyond the next civic
  // project, leaving masonry for the training yard if needed.
  if(!w.valid(line.entrance))return 0;
  const auto& gate=w.objects[line.entrance];
  Point front=facing(gate),across=right(front);
  auto coverGate=[&](){
    if(available<spec(Tower).cost[1]||side.stock[2]-keep[2]<spec(Tower).cost[2])return 0;
    const bool covered=w.valid(line.towers[0])||w.valid(line.towers[1]);
    for(int flank:{0,1}){
      if(w.valid(line.towers[flank]))continue;
      if(covered&&(!strategic||line.wings[flank].size()<18))continue;
      for(float depth:{3.95f,5.05f,3.38f,6.4f})for(float offset:{3.9f,5.f,6.3f,7.6f,8.3f}){
        auto p=gate.p+across*(flank?offset:-offset)-front*depth;
        if(!districtAllowed(w,player,Tower,p))continue;
        int tower=project(player,Tower,p);
        if(!tower)continue;
        line.towers[flank]=tower;
        available-=spec(Tower).cost[1];
        return tower;
      }
    }
    return 0;
  };

  // If stores permit, protect the approaches to a new tower in the same
  // contract round. A raiding town favours the timber returns first.
  bool firstFlanks=w.config.slots[player].raiders()&&line.wings[0].size()<6&&line.wings[1].size()<6;
  int first=firstFlanks?0:coverGate();
  const bool enclosed=line.wings[0].size()>=survey.core[0]&&line.wings[1].size()>=survey.core[1];
  const bool expand=enclosed&&extendBorough(w,player);
  int shorter=line.wings[1].size()<line.wings[0].size();
  for(int flank:{shorter,1-shorter}){
    auto& wing=line.wings[flank];
    if(wing.empty()||!w.valid(wing.back()))continue;
    const auto& alignment=survey.wing[flank];
    const size_t limit=expand?alignment.size():survey.core[flank];
    const int length=directed?5:growth?4:3;
    for(int n=0;n<length&&wing.size()<limit;++n){
      const auto piece=survey.place(town,alignment[wing.size()]);
      if(available<spec(piece.kind).cost[1])break;
      int id=wallSection(player,piece,0);
      if(!id)break;
      if(!flank&&wing.size()==survey.core[flank])
        w.notify(player,"Builders are enclosing the growing ward beyond the west gate.",piece.site);
      wing.push_back(id);
      available-=spec(piece.kind).cost[1];
      if(!first)first=id;
      if(piece.kind==Gate)break;
    }
  }
  if(firstFlanks&&!first)first=coverGate();
  return funded(first);
}
} // namespace battle::rts
