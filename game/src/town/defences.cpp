#include "community.hpp"
#include "layout.hpp"

namespace battle::rts {
using enum Kind;
namespace {
constexpr float bay=Proposal::spacing;
Point facing(const Object& post){
  return {std::sin(post.angle),std::cos(post.angle)};
}

// A gatehouse takes two bays on the caravan route. Fit both wings before
// spending anything. A passing cart or a player building may shift the
// frontage, but neither can leave half a gate in the middle of a street.
struct Frontage {
  Proposal gate{};
  int span=0;
  Proposal stake(int side,int index)const{
    return {Palisade,gate.site+gate.along*(side*(1.5f+index)*bay),gate.along};
  }
};
Frontage survey(const World& w,int player){
  District town(w.sides[player].capital);
  const bool frontier=w.config.map==Map::Frontier;
  const std::array depths=frontier?std::array{25.2f,25.6f,24.9f,26.f,13.8f}:
                                    std::array{18.f,18.9f,17.f,19.9f,16.1f};
  Frontage best;
  for(float x:depths)for(float offset:{0.f,.56f,-.56f}){
    auto p=town.at(x,offset);
    if(!w.canPlace(player,Gate,p)||!w.nav.straight(p-town.forward*2.f,p+town.forward*2.f))continue;
    Frontage next{{Gate,p,right(town.forward)}};
    for(int i=0;i<4;++i){
      if(!w.canPlace(player,Palisade,next.stake(1,i).site)||
         !w.canPlace(player,Palisade,next.stake(-1,i).site))break;
      ++next.span;
    }
    if(next.span>best.span)best=next;
    if(best.span==4)return best;
  }
  return best;
}

// Turn around the built-up district a few degrees at a time. The joining
// ends coincide even on a bend. Two flanking gates keep paths to fields
// and woodlots open. The rear remains accessible to a relief force.
Proposal extendWing(const World& w,int player,const Object& last,int side,bool hasGate){
  const Point centre=w.sides[player].capital;
  const Point normal=facing(last);
  const Point end=last.p+right(normal)*(side*bay*(last.kind==Gate?1.f:.5f));
  const Point radial=(end-centre).unit(),tangent=right(radial)*float(side);
  const float radius=w.config.map==Map::Frontier?32.f:21.8f;
  const float adjustment=std::clamp((radius-distance(centre,end))*.24f,-.45f,.60f);
  const Point desired=radial-tangent*adjustment;
  const float turn=wrap(std::atan2(desired.x,desired.z)-last.angle);
  if(dot(radial,District(centre).forward)<-.982f)return {};
  const bool branch=!hasGate&&dot(radial,District(centre).forward)<.25f;
  for(float offset:{0.f,.145f,-.145f,.33f,-.33f,.52f,-.52f}){
    const float a=last.angle+std::clamp(turn+offset,-.51f,.51f);
    Point front{std::sin(a),std::cos(a)};
    if(dot(front,radial)<.52f)continue;
    auto where=end+right(front)*(side*bay*(branch?1.f:.5f));
    if(!w.canPlace(player,branch?Gate:Palisade,where))continue;
    if(branch&&!w.nav.straight(where-front*2.f,where+front*2.f))continue;
    return {branch?Gate:Palisade,where,right(front)};
  }
  return {};
}
} // namespace

int Community::raiseDefences(int player,const TownView& t,Kind priority){
  auto& line=outworks[player];
  const auto& side=w.sides[player];
  const bool directed=t.leader.defenceOrder()||t.watch.guards||t.watch.archers||
                      t.market.office.atHome(TradePolicy::Defence);
  const bool alarm=std::ranges::any_of(t.families,[](const Family& f){return f.memory>25;});
  const bool strategic=directed||alarm||w.config.slots[player].bot()||w.config.map==Map::Frontier;
  const bool extraMarket=priority==Market&&w.count(player,Market)>=2;
  // The household economy comes first. Unpaid walls never displace a
  // player's plan, an urgent farm or an order to train a depleted watch.
  if(!w.householdVictory||!t.plans.empty()||t.watch.alert(w.tick)||t.war.threatened()||
     priority==Farm||residence(priority)||(priority==Market&&!extraMarket)||
     w.tick-line.lastOrder<tickRate*12||side.stock[0]<int(t.adults.size())||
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
  // A raiding settlement with several trading streets will secure its
  // first road before saving for another stall. All other towns keep
  // the full cost of that expansion in reserve.
  bool optional=!line.entrance&&((textile&&!requested)||
    (extraMarket&&w.config.slots[player].raiders()));
  // Hold the next civic bill, fuel for households and the actual training
  // queue. A standing sell order or a higher reserve is also a commitment.
  Stock keep=priority==Count||optional?Stock{}:spec(priority).cost;
  const auto watch=t.watchReport(w,player);
  int kits=std::max(0,std::min(watch.eligible,watch.vacancies())-t.armour);
  int bows=std::min(watch.eligible,watch.archers.vacancies());
  keep[1]+=2*kits+bowTimber*bows+std::max(10,int(t.adults.size()+6)/7);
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
    auto front=survey(w,player);
    if(front.span<3||w.objects.size()+2*front.span+1>maxObjects)return 0;
    if(available<spec(Gate).cost[1]+2*front.span*spec(Palisade).cost[1])return 0;
    line.entrance=wallSection(player,front.gate,0);
    for(int i=0;i<front.span;++i)for(int flank:{0,1}){
      int id=wallSection(player,front.stake(flank?1:-1,i),0);
      line.wings[flank].push_back(id);
    }
    w.notify(player,"The watch has marked a gate and palisade across the approach.",front.gate.site);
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
      if(covered&&(!strategic||line.wings[flank].size()<9))continue;
      for(float depth:{3.95f,5.05f,3.38f,6.4f})for(float offset:{3.9f,5.f,6.3f,7.6f,8.3f}){
        auto p=gate.p+across*(flank?offset:-offset)-front*depth;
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
  int shorter=line.wings[1].size()<line.wings[0].size();
  for(int flank:{shorter,1-shorter}){
    auto& wing=line.wings[flank];
    if(wing.empty()||!w.valid(wing.back()))continue;
    bool opening=std::ranges::any_of(wing,[&](int id){return w.objects[id].kind==Gate;});
    for(int n=0;n<2;++n){
      auto piece=extendWing(w,player,w.objects[wing.back()],flank?1:-1,opening);
      if(piece.kind==Count||available<spec(piece.kind).cost[1])break;
      int id=wallSection(player,piece,0);
      if(!id)break;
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
