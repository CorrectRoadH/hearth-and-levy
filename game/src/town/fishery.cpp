#include "community.hpp"
#include <utility>
#include "rts/hydrology.hpp"

namespace battle::rts {
namespace {
using enum Sailing;
constexpr int shoalSize=20;
constexpr float reach=144.f;
constexpr int renewal=8*tickRate;

int waterSquare(Point p) {
  return int(std::floor((p.x+edge)/16.f))+64*int(std::floor((p.z+edge)/16.f));
}
int remaining(const World& w,Point p) {
  auto it=std::ranges::find(w.shoals,waterSquare(p),&Shoal::sector);
  return it==w.shoals.end()?shoalSize:shoalSize-it->caught;
}
bool ownsWharf(const World& w,const Skiff& boat){
  if(!w.valid(boat.port))return false;
  const auto& dock=w.objects[boat.port];
  return dock.kind==Kind::Wharf&&dock.owner==boat.owner&&dock.complete();
}
Skiff* vessel(World& w,int port){
  auto it=std::ranges::find(w.boats,port,&Skiff::port);
  return it==w.boats.end()?nullptr:&*it;
}
bool passage(const Settings& s,Point from,Point to,std::vector<Point>& route){
  if(distance(from,to)<.1f){route={to};return true;}
  route=waterRoute(s,from,to,Skiff::beam);
  if(route.empty())return false;
  float metres=0;
  for(auto p:route){metres+=distance(from,p);from=p;}
  return metres<=reach;
}
// Sample nearby channels first. A distant patch is not a substitute
// for a route through the river. Each patch is shared by all crews.
bool pickGround(const World& w,Skiff& boat){
  for(int trial=0;trial<24;++trial){
    const float angle=boat.bow+((trial+boat.trips*3)%8-3.5f)*.47f;
    Point q=boat.berth+Point{steady::sin(angle),steady::cos(angle)}*(12.f+9.f*(trial/8));
    if(!navigableWater(w.config,q,1.8f)||remaining(w,q)<3)continue;
    if(std::ranges::any_of(w.boats,[&](const Skiff& other){
      return other.port!=boat.port&&other.afloat()&&distance(other.ground,q)<5;
    }))continue;
    if(passage(w.config,boat.berth,q,boat.course)){
      boat.ground=q;
      return true;
    }
  }
  return false;
}
}

bool Community::fitOut(int player,int port) {
  auto& t=towns[player];
  auto& timber=w.sides[player].stock[1];
  if(timber<Skiff::timber||w.skiff(port)||std::ranges::count(w.boats,player,&Skiff::owner)>=Skiff::perTown)return false;
  auto& dock=w.objects[port];
  auto anchor=berth(w.config,dock.p);
  if(!anchor)return false;
  Skiff craft;
  craft.owner=player;
  craft.port=port;
  craft.shore=dock.p;
  craft.p=craft.prev=craft.berth=anchor->boat;
  craft.heading=craft.lastHeading=craft.bow=anchor->heading;
  w.boats.push_back(craft);
  timber-=Skiff::timber;
  t.record(w.tick,Entry::Materials,Resource::Wood,Skiff::timber);
  return true;
}

std::string Community::fishery(int player,const Command& c){
  if(w.config.map!=Map::Estuary||c.value>=int(Fishery::Count)||!w.valid(c.target)||!c.ids.empty()||c.rate||c.serial)
    return "Choose a wharf on navigable water.";
  auto& dock=w.objects[c.target];
  if(dock.kind!=Kind::Wharf||dock.owner!=player||!dock.complete())return "Choose your own completed wharf.";
  auto action=Fishery(c.value);
  auto* boat=vessel(w,c.target);
  if(action==Fishery::Launch){
    if(boat)return "This landing already has a skiff.";
    if(!fitOut(player,c.target))return "Reserve 24 timber and a free berth. Each town can operate four skiffs.";
    return {};
  }
  if(!boat||boat->owner!=player)return "Build a skiff first.";
  if(action==Fishery::Return){
    boat->hold=true;
    boat->pending=FieldOrder::Count;
    if(boat->afloat())sendHome(*boat);
    else if(auto* r=towns[player].find(boat->crew)){
      if(r->job==Job::Fish&&r->workplace==c.target)cancel(*r,w.objects[r->id]);
      boat->crew=0;
    }
    return {};
  }
  if(action==Fishery::Resume){boat->hold=false;boat->rest=0;if(!boat->afloat())boat->ground={};return {};}
  if(boat->stage==Inward)return "Wait for the crew to land the catch.";
  if(w.sight[player].at(c.p)==0)return "Scout the water before marking a fishing ground.";
  if(distance(boat->berth,c.p)<5.f||!navigableWater(w.config,c.p,Skiff::beam))
    return "Choose deeper water away from the landing.";
  if(!remaining(w,c.p))return "Those shallows need time to recover.";
  std::vector<Point> course;
  if(!passage(w.config,boat->berth,c.p,course)||
      (boat->afloat()&&!passage(w.config,boat->p,c.p,course)))
    return "Choose a reachable fishing ground within 144 metres by water.";
  boat->course=std::move(course);
  boat->next=0;
  boat->ground=c.p;
  boat->rest=0;
  boat->hold=false;
  if(boat->afloat())boat->stage=Outward;
  return {};
}

int Community::landing(int player,Point near)const{
  int best=0;
  float cost=1e6f;
  for(auto& boat:w.boats){
    if(boat.owner!=player||!boat.idle()||boat.rest>w.tick||!ownsWharf(w,boat))continue;
    float d=distance(boat.shore,near);
    if(d<cost){cost=d;best=boat.port;}
  }
  return best;
}
void Community::contractBoat(Resident& r,Object&){
  vessel(w,r.workplace)->crew=r.id;
}
void Community::dispatchBoat(Resident& r,Object& u){
  auto* boat=vessel(w,r.workplace);
  if(!boat||boat->crew!=u.id||boat->hold){settle(r,u,false);return;}
  if(boat->stage==Fitting){
    if(--boat->remaining>0)return;
    boat->stage=Moored;
    towns[u.owner].log(w.tick,r,Entry::Launched,Resource::Wood,Skiff::timber);
  }
  if(boat->ground==Point{}||!remaining(w,boat->ground)||boat->course.empty()){
    if(!pickGround(w,*boat)){
      boat->rest=w.tick+12*tickRate;
      boat->crew=0;
      settle(r,u,false);
      return;
    }
  }
  auto& hall=w.objects[r.workplace];
  std::erase(hall.sheltered,u.id);
  u.inside=0;
  w.issue(u,{});
  u.afloat=true;
  u.prev=u.p=boat->berth;
  u.velocity={};
  boat->stage=Outward;
  boat->next=boat->remaining=0;
  r.agreement.due=w.tick+3*day;
}

void Community::net(Skiff& craft){
  if(--craft.remaining>0)return;
  auto& t=towns[craft.owner];
  const auto* r=t.find(craft.crew);
  const int sector=waterSquare(craft.p);
  auto it=std::ranges::find(w.shoals,sector,&Shoal::sector);
  if(it==w.shoals.end()){
    w.shoals.push_back({sector,0,w.tick});
    it=std::prev(w.shoals.end());
  }
  if(it->caught<shoalSize){++it->caught;++craft.cargo;}
  int limit=std::min(Skiff::capacity,6+(r?r->skills.level(Job::Fish):0));
  if(craft.cargo>=limit||it->caught>=shoalSize)sendHome(craft);
  else craft.remaining=tickRate;
}
void Community::sendHome(Skiff& boat){
  if(boat.stage==Inward||!boat.afloat())return;
  auto back=waterRoute(w.config,boat.p,boat.berth,Skiff::beam);
  if(back.empty()){
    // A smoothed corner can be too close to a bank for a fresh grid
    // search. Retrace the known clear segments to the home mooring.
    for(int i=std::min(boat.next,int(boat.course.size()))-1;i>=0;--i)back.push_back(boat.course[i]);
    back.push_back(boat.berth);
  }
  boat.course=std::move(back);
  boat.stage=Inward;
  boat.next=0;
}
void Community::redirectBoat(int id,const Command& c){
  for(auto& boat:w.boats)if(boat.crew==id&&boat.afloat()){
    // Accepting an override cancels the nets immediately. A rower
    // cannot teleport across the water to join a marching column.
    boat.pending=FieldOrder(c.value);
    boat.target=c.target;
    boat.destination=c.p;
    sendHome(boat);
    break;
  }
}
void Community::beach(Skiff& boat){
  auto& t=towns[boat.owner];
  auto* r=t.find(boat.crew);
  const int crew=boat.crew;
  boat.crew=0;
  boat.stage=Moored;
  boat.heading=boat.bow;
  boat.p=boat.berth;
  boat.course.clear();
  boat.ground={};
  boat.rest=w.tick+tickRate*5;
  const int caught=std::exchange(boat.cargo,0);
  const auto pending=std::exchange(boat.pending,FieldOrder::Count);
  if(!r||!w.valid(crew))return;
  auto& u=w.objects[crew];
  u.afloat=false;
  const bool intact=ownsWharf(w,boat);
  const bool worked=r->job==Job::Fish&&r->agreement.active();
  // Land on the dry side of the shed and free the berth. There is no
  // store credit while the skiff is at sea or after the shed is razed.
  u.p=u.prev=w.nearby(boat.shore,spec(Kind::Wharf).radius+1.f,crew);
  u.velocity={};
  w.issue(u,{});
  if(worked){
    const bool success=intact&&caught>0;
    if(success){
      int share=int(r->agreement.share);
      r->possessions[Resource::Fish]+=share;
      t.granary[Resource::Fish]+=caught-share;
      r->agreement.progress=caught;
      boat.landed+=caught;
      ++boat.trips;
      t.log(w.tick,*r,Entry::Landed,Resource::Fish,caught-share);
      if(share)t.log(w.tick,*r,Entry::Gathered,Resource::Fish,1);
    }else if(caught)t.log(w.tick,*r,Entry::Lost,Resource::Fish,caught);
    settle(*r,u,success);
  }
  if(pending!=FieldOrder::Count&&pending!=FieldOrder::Release){
    Command c{Verb::FieldOrder,int(pending),boat.target,boat.destination,{crew}};
    if(auto error=fieldOrder(boat.owner,c);!error.empty())w.notify(boat.owner,error,u.p);
  }
}

// Surrender and some player orders can publish a final view without a
// further sailing tick. Reconcile the hull before removing a dead resident
// and settling the wage they reserved. A missing rower cannot sail home.
void Community::settleFleet(int player){
  auto& t=towns[player];
  for(auto it=w.boats.begin();it!=w.boats.end();){
    auto& boat=*it;
    if(boat.owner!=player){++it;continue;}
    const bool dock=ownsWharf(w,boat);
    auto* fisher=t.find(boat.crew);
    const bool live=fisher&&w.valid(boat.crew)&&w.objects[boat.crew].owner==player;
    if(boat.afloat()){
      if(live){
        if(!dock)sendHome(boat);
        ++it;
        continue;
      }
      if(fisher)w.objects[boat.crew].afloat=false;
      if(boat.cargo)t.record(w.tick,Entry::Lost,Resource::Fish,boat.cargo);
    }else{
      if(!live)boat.crew=0;
      if(dock){++it;continue;}
      if(live&&fisher->job==Job::Fish&&fisher->workplace==boat.port)
        cancel(*fisher,w.objects[fisher->id]);
    }
    t.record(w.tick,Entry::Lost,Resource::Wood,Skiff::timber);
    it=w.boats.erase(it);
  }
}

void Community::sail(){
  if(w.config.map!=Map::Estuary)return;
  if(w.tick%tickRate==0){
    for(auto& patch:w.shoals)if(w.tick-patch.since>=renewal){
      --patch.caught;
      patch.since+=renewal;
    }
    std::erase_if(w.shoals,[](const Shoal& patch){return patch.caught<=0;});
  }
  for(auto& boat:w.boats){
    boat.prev=boat.p;
    boat.lastHeading=boat.heading;
    auto& t=towns[boat.owner];
    const auto* r=t.find(boat.crew);
    const bool crew=r&&w.valid(boat.crew)&&r->agreement.active()&&
                    r->job==Job::Fish&&r->workplace==boat.port;
    if(!boat.afloat()){
      if(!crew)boat.crew=0;
      continue;
    }
    if(!r||!w.valid(boat.crew)||w.objects[boat.crew].owner!=boat.owner)continue;
    if(!crew||!ownsWharf(w,boat)||t.watch.alert(w.tick)||w.tick>=r->agreement.due)sendHome(boat);
    if(boat.stage==Nets)net(boat);
    else if(boat.next<int(boat.course.size())){
      Point goal=boat.course[boat.next];
      const Point offset=goal-boat.p;
      const float angle=steady::atan2(offset.x,offset.z);
      const float delta=wrap(angle-boat.heading);
      boat.heading=wrap(boat.heading+std::clamp(delta,-.125f,.125f));
      float pulse=.9f+.1f*steady::sin(2*pi*(w.tick+boat.port)/float(1.55f*tickRate));
      float stride=2.85f*pulse*std::max(0.f,steady::cos(delta))*tickSeconds;
      if(offset.sq()<=stride*stride){
        boat.p=goal;
        ++boat.next;
        if(boat.next==int(boat.course.size())){
          if(boat.stage==Inward){beach(boat);continue;}
          boat.stage=Nets;boat.remaining=tickRate;
        }
      }else boat.p=boat.p+offset.unit()*stride;
    }
    if(w.valid(boat.crew)){
      auto& rower=w.objects[boat.crew];
      rower.p=boat.p;
      rower.prev=boat.prev;
    }
  }
  if(w.tick%(4*tickRate))return;
  for(int id:w.structures){
    const auto& dock=w.objects[id];
    if(dock.kind!=Kind::Wharf||!dock.complete()||!w.valid(id)||w.skiff(id))continue;
    const int p=dock.owner;
    const auto& t=towns[p];
    if((w.config.slots[p].delegated()||t.bonus[int(Job::Fish)]||
        std::ranges::any_of(t.adults,[](auto& r){return r.choice==Job::Fish;}))&&
        w.sides[p].stock[1]>Skiff::timber+4)fitOut(p,id);
  }
}
} // namespace battle::rts
