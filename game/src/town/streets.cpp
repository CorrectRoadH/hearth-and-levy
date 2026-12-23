#include "layout.hpp"
#include "perimeter.hpp"
#include <optional>

namespace battle::rts {
namespace {
using enum Kind;
Point frontOf(const Object& b) {
  return {steady::sin(b.angle),steady::cos(b.angle)};
}

// Keep the entrance visible from the nearest stretch of public street.
// A rounded court beside the hall connects the gate road to the cottages.
void green(const Object& hall,const Navigation& nav,std::vector<Point>& path) {
  District d(hall.p);
  for(auto knot:common){
    auto p=d.at(knot.x,knot.z);
    if(!nav.clear(p)||(!path.empty()&&!nav.straight(path.back(),p)))break;
    path.push_back(p);
  }
}

// Survey from the door back to the occupied end of the street. The
// portion beyond this house remains meadow until the next foundation.
// A player may have built in the way. In that case use the pathfinder.
bool extend(const District& d,const Parcel& lot,const Navigation& nav,
            const std::vector<Lane>& roads,Point start,std::vector<Point>& path){
  if(lot.street.empty()||!nav.clear(start))return false;
  auto at=[&](size_t i){auto p=lot.street[i];return d.at(p.x,p.z);};
  float best=100;
  size_t back=0;
  Point kerb;
  for(size_t i=1;i<lot.street.size();++i){
    Lane block{at(i-1),at(i),1};
    float gap=block.gap2(start);
    if(gap<best){best=gap;back=i-1;kerb=block.closest(start);}
  }
  std::vector<Point> survey{start};
  float metres=0;
  auto add=[&](Point p){
    if(int(survey.size())>=Object::streetLimit||!nav.clear(p)||!nav.straight(survey.back(),p))
      return false;
    metres+=distance(survey.back(),p);
    if(metres>maxStreetMetres)return false;
    survey.push_back(p);
    return true;
  };
  if(!add(kerb))return false;
  for(;;){
    Lane run{survey.back(),at(back),1};
    Point join;
    float gap=1.e9f;
    for(const auto& road:roads){
      for(auto p:{road.a,road.b,road.closest(run.a),road.closest(run.b)}){
        if(run.gap2(p)>sq(.11f))continue;
        float cost=(run.a-p).sq();
        if(cost<gap){gap=cost;join=p;}
      }
    }
    if(gap<1.e9f){
      if(gap>sq(.02f)&&!add(join))return false;
      path=std::move(survey);
      return true;
    }
    if(!back||!add(at(back)))return false;
    --back;
  }
}

Point shopLanding(const Navigation& nav,const Object& b) {
  Point facing=frontOf(b);
  // The fish counter and pontoon face the river. Porters and carts
  // approach via the dry entrance on the opposite side.
  if(b.kind==Wharf)facing=facing*(-1.f);
  for(int n=0;n<32;++n){
    float a=((n+1)/2)*(n%2?1.f:-1.f)*pi/16;
    auto p=b.p+(facing*steady::cos(a)+right(facing)*steady::sin(a))*(b.radius()+.87f);
    if(nav.clear(p))return p;
  }
  return b.p;
}

// Connect the landing to an older street or side lane. Compare several
// nearby junctions: the closest point can lie behind a warehouse wall.
// Only terrain changes invoke this search, never a frame or menu update.
void connect(Navigation& nav,const std::vector<Lane>& roads,Point start,std::vector<Point>& path) {
  if(!nav.clear(start))return;
  struct Choice { Point end; float gap; };
  std::array<Choice,6> choices;
  for(auto& c:choices)c.gap=1e9f;
  for(const auto& lane:roads) {
    Point end=lane.closest(start);
    float gap=(end-start).sq();
    if(gap>=choices.back().gap||!nav.clear(end))continue;
    size_t at=0;
    while(at<choices.size()&&choices[at].gap<=gap){
      if((choices[at].end-end).sq()<.35f)break;
      ++at;
    }
    if(at>=choices.size()||choices[at].gap<=gap)continue;
    for(size_t n=choices.size()-1;n>at;--n)choices[n]=choices[n-1];
    choices[at]={end,gap};
  }
  Route route;
  float best=1e9f;
  for(const auto& candidate:choices) {
    if(candidate.gap>=best*best||candidate.gap>sq(40.f))break;
    if(!nav.find(start,candidate.end,route))continue;
    std::vector<Point> branch{start};
    float length=0;
    while(!route.corners.empty()&&int(branch.size())<Object::streetLimit) {
      // Skip diagonal stair steps along an unobstructed contour.
      auto end=std::ranges::find_if(route.corners,[&](Point p){return nav.straight(branch.back(),p);});
      if(end==route.corners.end())break;
      length+=distance(branch.back(),*end);
      branch.push_back(*end);
      route.corners.erase(end,route.corners.end());
    }
    if(!route.corners.empty()||length>maxStreetMetres||length>=best)continue;
    path=std::move(branch);
    best=length;
  }
}

void quantise(std::vector<Point>& path){
  // Match the compact wire coordinates, including for a joining player.
  // Rounding a landing up into the next metre could place it in a wall.
  auto fit=[](float x){
    return std::min(std::round(x*128.f)/128.f,std::floor(x)+127.f/128.f);
  };
  for(auto& p:path)p={fit(p.x),fit(p.z)};
}
} // namespace

void World::connectStreets(){
  const auto trunk=highways(config);
  for(const auto& segment:trunk)nav.pave(segment.a,segment.b,segment.width);
  std::array<std::vector<Lane>,players> network;
  // Workers can step between the furrows. New cart tracks, however,
  // must go round the field and any coppice that can grow back over a
  // doorstep. Only an unconnected landing needs this extra survey.
  std::optional<Navigation> fields;
  bool surveyed=false;
  auto roadMap=[&]() -> Navigation& {
    if(!surveyed){
      for(int id:structures){
        const auto& plot=objects[id];
        if(!plot.alive()||!plot.complete()||(plot.kind!=Kind::Farm&&plot.kind!=Kind::Pasture))continue;
        if(!fields)fields.emplace(nav);
        fields->obstacle(plot.p,plot.radius());
      }
      if(config.map==Map::Frontier)for(const auto& tree:objects){
        if(tree.kind!=Kind::Tree||tree.alive())continue;
        if(!fields)fields.emplace(nav);
        fields->obstacle(tree.p,.61f);
      }
      // Survey access to outer fields through the future gates. This is
      // a separate chart, never a collision or visibility change in play.
      const auto& ring=perimeter(config);
      for(const auto& realm:sides){
        if(!realm.base)continue;
        const District d(realm.capital);
        if(!fields)fields.emplace(nav);
        for(const auto& wing:ring.wing)for(const auto& post:wing)
          if(post.kind!=Kind::Gate)
            fields->obstacle(d.at(post.site.x,post.site.z),spec(post.kind).radius);
      }
    }
    surveyed=true;
    return fields?*fields:nav;
  };
  for(int id:structures){
    auto& b=objects[id];
    if(!b.alive()||b.owner<0||b.owner>=players||fortification(b.kind))continue;
    auto& roads=network[b.owner];
    if(roads.empty())roads=trunk;
    auto& path=b.street;
    if(path.empty()){
      auto& chart=roadMap();
      if(b.kind==Kind::Town)green(b,chart,path);
      else {
        Point porch=residence(b.kind)?streetLanding(b):shopLanding(chart,b);
        if(!chart.clear(porch))porch=shopLanding(chart,b);
        const District d(sides[b.owner].capital);
        if(!extend(d,address(*this,b),chart,roads,porch,path))
          connect(chart,roads,porch,path);
      }
      if(path.size()<2)path.clear();
      quantise(path);
    }
    // Carry the lane through the entrance, but leave its centreline off
    // the public map of an observer who cannot see the whole approach.
    float width=streetWidth(b.kind);
    for(size_t i=1;i<path.size();++i){
      Lane segment{path[i-1],path[i],width};
      nav.pave(segment.a,segment.b,width,b.owner);
      roads.push_back(segment);
    }
  }
}

void World::sampleTraffic(){
  // Split the streets into four groups. A given street is visited once
  // a second, only while still wearing in. Count a walker once across
  // all bends. Idlers, teleports and a rival's activity leave no record.
  static_assert(tickRate%4==0);
  const int group=tick/(tickRate/4)%4;
  for(int id:structures){
    if(id%4!=group)continue;
    auto& b=objects[id];
    const auto& path=b.street;
    if(!b.alive()||path.size()<2||b.traffic>=trafficBands.back())continue;
    Point centre=(path.front()+path.back())*.5f;
    float reach=0;
    for(auto p:path)reach=std::max(reach,(p-centre).sq());
    const float width=streetWidth(b.kind);
    int passes=0;
    space.around(centre,std::sqrt(reach)+width+.48f,[&](int actor){
      const auto& u=objects[actor];
      if(!mobile(u.kind)||u.owner!=b.owner||!u.active())return;
      const float moved=(u.prev-u.p).sq();
      if(moved<sq(.018f)||moved>sq(.48f))return;
      for(size_t n=1;n<path.size();++n){
        const Lane lane{path[n-1],path[n],width};
        if(lane.gap2(u.p)>sq(width))continue;
        passes+=u.kind==Kind::Trader?2:1;
        break;
      }
    });
    b.traffic=uint8_t(std::min<int>(trafficBands.back(),b.traffic+passes));
  }
}

bool seenStreet(const Object& b,const Vision& sight,int player){
  if(b.street.size()<2)return false;
  if(b.owner==player)return true;
  // A diagonal can just nick an unseen tile between samples. Check the
  // width of the road as well as its centre. The distance from the
  // middle of a two-metre tile to its furthest corner is sqrt(2).
  const float width=streetWidth(b.kind);
  Point a=b.p;
  for(auto end:b.street){
    Lane segment{a,end,width};
    const int lo=Vision::cell({std::min(a.x,end.x)-width,std::min(a.z,end.z)-width});
    const int hi=Vision::cell({std::max(a.x,end.x)+width,std::max(a.z,end.z)+width});
    constexpr int side=Vision::side;
    for(int z=lo/side;z<=hi/side;++z)for(int x=lo%side;x<=hi%side;++x){
      if(sight.tiles[z*side+x]==2)continue;
      if(segment.gap2({2*x+1-edge,2*z+1-edge})<=sq(width+1.415f))return false;
    }
    a=end;
  }
  return true;
}
} // namespace battle::rts
