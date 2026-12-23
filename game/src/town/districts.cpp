#include "layout.hpp"
#include "perimeter.hpp"
#include "leadership.hpp"
#include "rts/homes.hpp"
#include "rts/hydrology.hpp"

namespace battle::rts {
using enum Kind;
namespace {
enum class Quarter { Homes, Market, Workshops, Fields, Watch, Mines };
Quarter quarter(Kind k){
  if(residence(k))return Quarter::Homes;
  if(k==Farm||k==Pasture)return Quarter::Fields;
  if(k==Barracks||k==Range||k==Tower||k==Armoury)return Quarter::Watch;
  if(k==Depot)return Quarter::Mines;
  if(k==Market||k==Tailor)return Quarter::Market;
  return Quarter::Workshops;
}
// The public approach is known from the start. Other towns' private
// footpaths never participate in our siting or door alignment decisions.
std::vector<Lane> nearbyStreets(const World& w,int owner,Point centre){
  auto streets=highways(w.config);
  std::erase_if(streets,[&](const Lane& lane){return lane.gap2(centre)>sq(40.f);});
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(!b.alive()||b.owner!=owner)continue;
    for(size_t i=1;i<b.street.size();++i)
      streets.push_back({b.street[i-1],b.street[i],streetWidth(b.kind),uint8_t(wearGrade(b))});
  }
  return streets;
}

// Estimate the new catchment from occupied and planned houses. Reward a
// shorter walk for the least served streets. A second stall alongside a
// working one offers little benefit, even when the frontage is busy.
struct Catchment {
  struct Home { Point p; float nearest=38; };
  std::vector<Home> homes;
  std::vector<Point> stalls;
  void survey(){
    for(auto& h:homes)for(auto p:stalls)
      h.nearest=std::min(h.nearest,distance(h.p,p));
    std::ranges::stable_sort(homes,std::greater<>{},&Home::nearest);
  }
  Point frontageLot(int n,Point centre,float angle)const{
    if(!homes.empty())centre=homes[(n/8)%std::min<size_t>(homes.size(),6)].p;
    return centre+Point{steady::cos(angle),steady::sin(angle)}*(6.92f+.75f*(n%4));
  }
  float benefit(Point where)const{
    float savings=0, demand=0, best=0;
    for(auto h:homes){
      const float need=std::max(1.f,h.nearest-10.f);
      const float saved=std::max(0.f,h.nearest-distance(h.p,where));
      savings+=saved*need;
      demand+=need;
      best=std::max(best,saved);
    }
    return 3.2f*savings/std::max(1.f,demand)+.42f*best;
  }
};

// A lane starts at a known junction. Each frontage takes its building
// line and normal from the lane. Leave a gap for the short lane north of
// the market, across the green from the longer residential street.
constexpr Point homes[]{{-5.66f,3.79f},{-8.15f,3.42f},{-13.41f,3.87f},
  {-18.72f,4.06f},{-24.04f,3.61f},{-29.4f,2.73f},{-34.83f,1.38f}};
constexpr Point fields[]{{5.74f,.52f},{5.54f,-2.32f},{3.87f,-4.82f},{1.39f,-6.13f},
  {-2.37f,-6.77f},{-7.32f,-7.18f},{-12.71f,-8.86f},{-18.49f,-9.78f},
  {-24.38f,-9.68f},{-30.12f,-8.98f}};
constexpr Point craft[]{{-5.66f,3.79f},{-5.34f,1.39f},{-5.27f,-1.42f},
  {-5.98f,-4.88f},{-7.32f,-7.18f},{-12.71f,-8.86f},{-18.49f,-9.78f},
  {-24.38f,-9.68f},{-30.12f,-8.98f}};
constexpr Point gate[]{{8.15f,.30f},{11,0},{15,0}};
constexpr Point watch[]{{12.39f,0},{13.42f,-3.81f},{13.56f,-8.42f},
  {12.42f,-13.67f},{9.83f,-15.21f},{6.87f,-15.77f}};
constexpr Point croft[]{{-5.66f,3.79f},{-4.63f,7.18f},{-4.37f,10.74f},
  {-9.73f,10.59f},{-15.22f,10.82f},{-20.57f,10.94f}};
constexpr Point heath[]{{-5.66f,3.79f},{-8.15f,3.42f},{-13.41f,3.87f},
  {-18.72f,4.06f},{-24.04f,3.61f},{-22.79f,5.52f},{-22.f,8.41f},
  {-22.12f,11.23f},{-23.59f,16.35f},{-22.78f,21.54f}};
constexpr Point outerCorner{-26.13f,10.16f};

// A separate ward grows along the far side of the western gate. The first
// frontages face the through street, then the side streets take the overflow.
constexpr Point borough[]{{-18.72f,4.06f},{-24.04f,3.61f},{-29.4f,2.34f},
  {-32.75f,1.84f},{-36.6f,1.84f},{-41.55f,1.74f},{-46.71f,1.29f},
  {-51.91f,1.56f},{-57.27f,1.84f}};
constexpr Point northRow[]{{-36.6f,1.84f},{-40.13f,1.77f},{-40.23f,-3.42f},
  {-41.16f,-7.92f},{-46.55f,-8.64f},{-51.93f,-8.21f},{-56.96f,-7.36f}};
constexpr Point southRow[]{{-36.6f,1.84f},{-40.13f,1.77f},{-40.42f,6.81f},
  {-41.43f,11.32f},{-46.67f,12.26f},{-52.17f,12.12f},{-57.31f,11.24f}};
// Once the first plots are farmed, new fields line the outside approach
// to the agricultural gate. The middle of the road is left for carts.
constexpr Point farmRoad[]{{-2.37f,-6.77f},{-3.43f,-11.28f},{-3.54f,-17.05f},
  {-3.54f,-22.61f},{-3.16f,-28.67f},{-1.97f,-34.99f},{-.76f,-41.31f}};

// The established town can extend the headland beyond its last field.
// Keep an outer market near the junction with the farmhouses and farms.
constexpr Point headland[]{{-7.72f,-20.16f},{-10.44f,-19.76f},
  {-10.58f,-23.46f},{-10.07f,-27.32f},{-15.6f,-27.63f},
  {-21.13f,-27.38f},{-26.6f,-26.35f}};
constexpr Point eastFields[]{{2.33f,-20.06f},{6.24f,-20.84f},{9.52f,-21.43f},
  {9.85f,-24.5f},{10.04f,-28.06f},{12.65f,-28.42f},{18.22f,-28.19f},{21.44f,-27.54f}};
constexpr Point upperFields[]{{-10.07f,-27.32f},{-9.8f,-31.3f},{-9.75f,-36.74f},
  {-9.75f,-40.07f},{-9.12f,-45.91f},{-7.61f,-52.23f},{-6.04f,-58.62f}};
constexpr Point crofts[]{{-13.86f,-19.41f},{-20.5f,-19.46f},
  {-24.63f,-18.21f},{-27.39f,-14.33f},{-28.46f,-9.22f},
  {-27.87f,-3.66f},{-28.11f,3.27f}};

void reserve(std::vector<Lane>& streets,const District& d){
  auto add=[&](std::span<const Point> course){
    for(size_t i=1;i<course.size();++i){
      auto a=course[i-1],b=course[i];
      streets.push_back({d.at(a.x,a.z),d.at(b.x,b.z),.94f});
    }
  };
  add(homes);
  add(fields);
  add(croft);
  add(std::span{craft}.first<5>());
  add(std::span{heath}.subspan<4>());
}
} // namespace

std::vector<Parcel> parcels(Kind k,uint32_t seed,bool established){
  std::vector<Parcel> lots;
  lots.reserve(36);
  // A frontage is a station on a measured length of street. Neighbouring
  // parcels share a bearing. Shallow, seeded setbacks vary their eaves.
  auto add=[&](std::span<const Point> road,float station,float side,float order){
    const auto segment=std::min(size_t(station),road.size()-2);
    const Point a=road[segment],tangent=road[segment+1]-a;
    const auto front=right(tangent).unit()*side;
    const auto kerb=a+tangent*(station-float(segment));
    float setback=spec(k).radius+1.45f+.23f*(random(++seed)-.5f);
    if(k==Farm&&order==0)setback+=.5f; // Wider verge on the common.
    lots.push_back({kerb-front*setback,front,road,order});
  };
  if(established){
    if(k==Farm||k==Pasture){
      add(headland,3.84f,1,0);
      add(headland,5.02f,1,1);
      add(headland,6.f,1,2);
      add(eastFields,5.08f,-1,1);
      add(eastFields,6.08f,-1,2);
      add(crofts,1.87f,1,1);
      add(crofts,3.42f,1,3);
    }else if(k==Market){
      add(crofts,1.43f,-1,0);
      add(heath,7.48f,-1,0);
    }else if(residence(k)){
      add(crofts,1.92f,1,0);
      add(crofts,2.94f,1,1);
      add(crofts,3.95f,1,2);
      add(crofts,4.93f,1,3);
      add(crofts,5.78f,1,4);
      add(heath,6.02f,1,5);
    }
  }
  if(residence(k)){
    add(homes,1.07f,-1,0);
    add(homes,2.03f,-1,0);
    add(homes,2.52f,1,1);
    add(homes,3.04f,-1,2);
    add(homes,3.54f,1,3);
    add(croft,2.13f,-1,4);
    add(croft,3.10f,-1,4);
    add(croft,4.08f,-1,5);
    add(croft,5.f,-1,6);
    add(homes,4.63f,1,7);
    add(homes,5.73f,1,11);
    for(int n=0;n<3;n++){
      add(heath,6.78f+n,-1,8.f+n);
      add(heath,6.97f+n,1,8.5f+n);
    }
  }else if(k==Market){
    lots.push_back({marketCorner,Point{.08f,1}.unit(),homes,0});
    lots.push_back({outerCorner,Point{1.f,.04f}.unit(),heath,1});
    add(homes,3.56f,1,1);
    add(homes,4.07f,-1,1);
    add(croft,4.07f,-1,1);
    add(heath,7.48f,-1,2);
    add(craft,6.2f,1,3);
    add(fields,4.11f,1,3);
  }else if(k==Farm){
    add(fields,3.55f,1,0);
    add(fields,5.18f,1,1);
    add(fields,5.93f,1,2);
    add(fields,7.01f,1,3);
    add(fields,8.04f,1,4);
    add(fields,8.99f,1,5);
  }else if(k==Pasture){
    add(fields,6.54f,1,0);
    add(fields,7.91f,1,1);
    add(fields,5.24f,1,2);
  }else if(k==Tailor||k==Weaver||k==Forge||k==Workshop||k==Tannery){
    if(k==Tailor)add(homes,2.54f,1,0);
    add(craft,5.49f,-1,k==Tailor?0.f:5.f);
    add(craft,6.54f,-1,k==Weaver?0.f:2.f);
    add(craft,7.72f,-1,k==Tannery?0.f:3.f);
    add(craft,8.91f,-1,4);
  }else if(k==Barracks||k==Range||k==Tower||k==Armoury){
    add(gate,.49f,1,0);
    add(gate,.32f,-1,1);
    add(watch,4.44f,1,2);
    add(watch,2.91f,-1,3);
  }
  if(residence(k)||k==Market){
    for(int n=0;n<4;++n)for(float side:{1.f,-1.f}){
      add(borough,5.f+n,side,3.f+n);
      if(established)add(side>0?northRow:southRow,3.f+n,side,6.f+n);
    }
  }else if(k==Farm||k==Pasture){
    for(int n=0;n<3;++n)for(float side:{1.f,-1.f}){
      if(established)add(upperFields,4.f+n,side,3.f+n);
      else add(farmRoad,4.f+n,side,5.f+n);
    }
  }
  return lots;
}

Parcel address(const World& w,const Object& b){
  const District d(w.sides[b.owner].capital);
  const auto p=d.local(b.p);
  if(w.config.map==Map::Frontier){
    auto plot=frontierAddress(p,b.kind);
    if(!plot.street.empty())return plot;
  }
  for(auto lot:parcels(b.kind,w.config.seed,w.config.map==Map::Frontier))
    if((lot.p-p).sq()<sq(.025f))return lot;
  return {};
}

std::array<TownPlot,512> plots(const World& w,int player,Kind kind,Point origin,const Leadership& leader){
  const District d(w.sides[player].capital);
  const float r=spec(kind).radius;
  const Quarter zone=quarter(kind);
  const TownGoal goal=leader.resident?leader.current:TownGoal::Auto;
  auto streets=nearbyStreets(w,player,origin);
  const bool frontier=w.config.map==Map::Frontier;
  const auto& ring=perimeter(w.config);
  const bool newWard=(zone==Quarter::Homes||kind==Market)&&extendBorough(w,player);
  const auto lots=parcels(kind,w.config.seed,frontier);
  if(!frontier)reserve(streets,d);
  std::vector<Point> neighbours;
  Catchment shops;
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(!b.alive()||b.owner!=player||fortification(b.kind)||b.kind==Town)continue;
    if(kind==Market&&residence(b.kind))shops.homes.push_back({d.local(b.p)});
    if(b.kind==Market)shops.stalls.push_back(d.local(b.p));
    if(quarter(b.kind)!=zone)continue;
    neighbours.push_back(b.p);
  }
  if(kind==Market)shops.survey();
  const bool extension=kind==Market&&!shops.stalls.empty();
  const Point square=shops.stalls.empty()?marketCorner:shops.stalls.front();
  const bool extendFields=frontier&&zone==Quarter::Fields&&neighbours.size()>=6;
  Point focus{};
  switch(zone){
    case Quarter::Homes:focus={-14.8f,3.41f};break;
    case Quarter::Market:focus=square;break;
    case Quarter::Workshops:focus=kind==Tannery?Point{-22,-5}:Point{-15,-4};break;
    case Quarter::Fields:
      if(extendFields)focus={-2.6f,-29.2f};
      else focus=kind==Pasture?Point{-10.94f,-15.49f}:Point{-1.62f,-12.14f};
      break;
    case Quarter::Watch:focus={10.1f,-8.18f};break;
    case Quarter::Mines:focus=d.local(origin)+Point{-4.3f,0};break;
  }
  const unsigned salt=hash(w.config.seed^uint32_t(kind)*66611u);
  const float cycle=float((w.tick/(tickRate*4))%31)*.137f;
  std::array<TownPlot,512> result;
  for(int n=0;n<int(result.size());++n){
    // Extend a district first. A second, progressively wider sweep finds
    // infill sites around obstacles or unplanned human construction.
    const bool frontageLot=n<int(lots.size());
    Point where;
    if(frontageLot){
      const Point lot=lots[n].p;
      where=d.at(lot.x,lot.z);
    }else if(newWard&&n>=320&&n<384){
      // Infill the outer ward separately. A single search centred on
      // the keep can only reach the inside bank of the old rampart.
      const float angle=n*2.399963f+cycle;
      const float x=.5f*(ring.west+ring.outer)+steady::cos(angle)*(5.f+n%8);
      const float z=Proposal::spacing+steady::sin(angle)*(frontier?1.4f:1.f)*(5.f+n%9);
      where=d.at(x,z);
    }else if(extension&&n<64){
      auto lot=shops.frontageLot(n,square,n*2.399963f+random(salt));
      where=d.at(lot.x,lot.z);
    }else{
      const int i=n-int(lots.size());
      float a=2*pi*random(salt)+i*2.399963f+(i<128?0.f:cycle);
      float radius=kind==Depot?5.1f+.0074f*n:i<128?8.2f+.082f*i:10.f+.047f*n;
      where=origin+(d.forward*steady::cos(a)+d.side*steady::sin(a))*radius;
    }
    const Point p=d.local(where);
    float score=.31f*distance(where,origin)+.66f*distance(p,focus)+1.42f*random(salt+n);
    if(extension)score*=.19f;
    if(newWard&&ring.borough(p)&&!extension)score-=22.f;
    if(frontageLot){
      // A frontage may use a closer legal spacing than an isolated
      // building since its access and road are reserved in advance.
      score+=extension?-3.f:kind==Market&&n==0?-53.f:1.46f*lots[n].order-29.f;
    }

    float nearest=sq(18.f);
    for(auto other:neighbours)nearest=std::min(nearest,(other-where).sq());
    float spacing=std::max(0.f,std::sqrt(nearest)-2*r-1.65f);
    if(!neighbours.empty()&&!extension)score+=.45f*spacing;
    float margin=12.f;
    float junction=0;
    for(const auto& lane:streets){
      float gap=lane.gap2(where);
      if(gap<sq(margin+r+lane.width))margin=std::sqrt(gap)-r-lane.width;
      if(margin<.19f)break;
      if(zone==Quarter::Market&&gap<sq(3.f+r+lane.width))
        junction+=.44f+.21f*lane.wear;
    }
    if(margin<.19f)score+=100;
    else score+=.24f*std::abs(margin-1.09f);
    if(kind==Market)score-=shops.benefit(p);
    if(zone==Quarter::Market)
      score-=std::min(3.5f,junction)*(goal==TownGoal::Trade?1.63f:1.f);
    if(shops.stalls.empty()&&kind!=Market&&distance(p,square)<r+spec(Market).radius+.62f)score+=38;
    if(!frontier&&shops.stalls.size()<=1&&kind!=Market&&
       distance(p,outerCorner)<r+spec(Market).radius+.62f)score+=36;
    // When a town has already filled its farm lanes, use an outer
    // headland before turning a busy entrance or trading yard into a field.
    if(extendFields&&p.z>-17)score+=35;

    // The appointed leader's present brief sets land priorities. This
    // ranking only applies to automatic projects, never an explicit plan.
    switch(goal){
      case TownGoal::Housing:
        if(zone==Quarter::Homes)score+=1.5f*spacing+.62f*std::abs(margin-1.04f);
        else if(zone!=Quarter::Market&&p.x<-8&&std::abs(p.z)<10+r)score+=16;
        break;
      case TownGoal::Food:
        if(zone==Quarter::Fields)score+=.77f*spacing+.51f*distance(p,extendFields?focus:Point{2,-10});
        else if(p.z<-8&&std::abs(p.x)<11+r)score+=14;
        break;
      case TownGoal::Trade:
        if(zone==Quarter::Market)score+=.71f*std::abs(margin-.69f);
        else if(zone==Quarter::Workshops)score+=1.23f*distance(p,square);
        else if(distance(p,square)<9+r)score+=15;
        break;
      case TownGoal::Defence:
        if(zone==Quarter::Watch)score+=1.2f*distance(p,{17,0});
        else if(zone!=Quarter::Mines)score+=.81f*std::max(0.f,p.x+4);
        break;
      default:break;
    }
    // Maintain a clear road and leave the gate, tower and flanking walls
    // room to be built. A cramped site is still available as a last resort.
    if(p.x>0&&p.x<27&&std::abs(p.z)<r+1.8f)score+=120;
    if(w.config.map!=Map::Frontier&&p.x>14-r&&p.x<23+r&&std::abs(p.z)<10+r)score+=51;
    if(n>=384)score+=29;
    bool firstField=kind==Farm&&neighbours.empty();
    result[n]={where,score,(!frontageLot||firstField)&&n<384};
  }
  std::ranges::stable_sort(result,{},&TownPlot::score);
  return result;
}

float streetFacing(const World& w,const Object& building){
  if(building.owner<0||building.owner>=players)return building.angle;
  if(building.kind==Wharf){
    if(auto landing=berth(w.config,building.p))return landing->heading;
  }
  const District d(w.sides[building.owner].capital);
  Point p=d.local(building.p);
  const auto lot=address(w,building);
  if(!lot.street.empty()){
    auto normal=d.forward*lot.front.x+d.side*lot.front.z;
    return steady::atan2(normal.x,normal.z);
  }
  // Include the completed side lanes. A shop can face a neighbouring
  // market and a new row of cottages can face the older row across it.
  Point destination=d.at(std::clamp(.62f*p.x,-4.f,16.f),0);
  float best=sq(18.f);
  for(const auto& lane:nearbyStreets(w,building.owner,building.p)){
    Point kerb=lane.closest(building.p);
    const Point delta=kerb-building.p;
    float cost=delta.sq();
    if(cost>=best||cost<sq(.6f)||!w.nav.clear(kerb))continue;
    Point landing=building.p+delta.unit()*(building.radius()+.81f);
    if(!w.nav.straight(landing,kerb))continue;
    best=cost;
    destination=kerb;
  }
  Point to=destination-building.p;
  float aim=steady::atan2(to.x,to.z);
  if(!residence(building.kind))return aim;
  const auto faction=w.faction(building.owner);
  auto door=homeDoor(building,faction)-building.p;
  for(int n=0;n<20;++n){
    float a=aim+((n+1)/2)*(n%2?.31416f:-.31416f);
    Point front{steady::sin(a),steady::cos(a)};
    const auto landing=building.p+front*(building.radius()+.82f)+right(front)*door.x;
    if(w.nav.clear(landing)&&w.nav.clear(landing+front*.56f))return wrap(a);
  }
  return aim;
}

} // namespace battle::rts
