#include "layout.hpp"
#include "perimeter.hpp"
#include "rts/hydrology.hpp"

namespace battle::rts {
using enum Kind;
namespace {
struct Dice {
  uint32_t state;
  float operator()(){ return random(++state); }
  float spread(float span){ return (2*(*this)()-1)*span; }
};
// Each founding town shares the trade network, with a wayside market
// outside its own gate. Established Frontier towns contest the central
// posts, encouraging caravans to cross the valley.
Point wayhouse(Point capital){
  return District(capital).at(39.5f,14.5f);
}
Point quayPost(Point capital){
  return District(capital).at(29.f,13.f);
}
Point riverPost(float bank){return {41*bank,-24.f};}
}

void foundingCamp(World& w,int player){
  auto& side=w.sides[player];
  const District district(side.capital);
  // Use matching distances on opposing seats. Small asymmetries in each
  // place are deliberate, without giving one opponent a shorter harvest.
  Dice dice{hash(w.config.seed+uint32_t(w.config.map)*3229u)};
  auto at=[&](float x,float z,float jitter=0){
    float dx=dice.spread(jitter), dz=dice.spread(jitter);
    return district.at(x+dx,z+dz);
  };
  auto foundation=[&](Kind kind,Point p,Point front){
    int id=w.spawn(kind,player,p,false);
    auto& b=w.objects[id];
    b.angle=b.lastAngle=steady::atan2(front.x,front.z);
    return id;
  };
  const Point forward=district.forward, across=district.side;
  side.base=foundation(Town,district.centre,forward+across*.36f);
  // The first two front doors address the same lane that future homes
  // and the market will face. Keep this stretch clear of the woodlot.
  auto homes=parcels(House,w.config.seed);
  for(int i:{0,1}){
    const auto& h=homes[i];
    foundation(House,district.at(h.p.x,h.p.z),forward*h.front.x+across*h.front.z);
  }

  // Leave a broad approach for the watch and a short walk to the first
  // wood, berries and ore. The trees form two uneven lobes around a glade.
  w.spawn(Berries,-1,at(-1.58f,8.33f,.18f));
  w.spawn(Berries,-1,at(-1.89f,11.64f,.18f));
  w.spawn(Rock,-1,at(6.53f,-11.51f,.24f));
  w.spawn(Ore,-1,at(8.73f,5.07f,.22f));
  w.spawn(Ore,-1,at(10.48f,8.87f,.22f));
  constexpr Point stand[]{
    {2.4f,9.9f},{5.9f,10.8f},{1.2f,13.4f},{4.4f,14.4f},{8.1f,13.8f},
    {-.04f,16.44f},{3.f,17.84f},{6.37f,18.32f},{9.8f,17.1f},{12.1f,13.8f},
    {-7.62f,18.43f},{-10.94f,18.04f},{-13.96f,18.21f},{-15.4f,26.52f},{-18.8f,25.94f}
  };
  for(auto p:stand)w.spawn(Tree,-1,at(p.x,p.z,.43f));

  // Four households gathering in pairs, facing one another and the first
  // work sites. Everyone starts on a free navigation cell, clear of the door.
  constexpr Point gathering[]{
    {-4.24f,3.64f},{-4.94f,4.78f},{-1.45f,5.45f},{-.21f,5.59f},
    {2.39f,4.89f},{3.77f,5.09f},{5.71f,2.21f},{5.85f,.73f}
  };
  std::array<int,2> founders{};
  int i=0;
  for(auto p:gathering){
    auto& u=w.objects[w.spawn(Worker,player,at(p.x,p.z,.145f))];
    const Point toward=district.at(gathering[i^1].x,gathering[i^1].z)-u.p;
    u.angle=u.lastAngle=steady::atan2(toward.x,toward.z)+dice.spread(.55f);
    auto fit=people::bodyFor(u.appearance);
    while(founders[int(fit)]>=4){
      u.appearance=hash(u.appearance+0x9e3779b9u);
      fit=people::bodyFor(u.appearance);
    }
    ++founders[int(fit)];
    for(auto& item:u.outfit.worn)item.fit=fit;
    ++i;
  }
}

std::vector<Lane> highways(const Settings& settings) {
  std::vector<Lane> roads;
  const auto regions=settings.startingRegions();
  Dice dice{hash(settings.seed^0x839dff95u)};
  auto way=[&](Point from,Point to,float width){
    float span=distance(from,to);
    if(span<.1f)return;
    const Point across=right(to-from).unit();
    const int segments=int(span/9)+1;
    const float phase=dice()*2*pi;
    auto prev=from;
    for(int n=1;n<=segments;++n){
      float t=float(n)/segments;
      float bend=std::min(span*.1f,3.5f)*steady::sin(t*pi)*steady::sin(phase+1.8f*pi*t);
      auto p=from+(to-from)*t+across*bend;
      roads.push_back({prev,p,width});
      prev=p;
    }
  };
  if(settings.map==Map::Estuary){
    for(const auto& crossing:bridges(settings)){
      roads.push_back({crossing.a,crossing.b,1.62f});
      for(float bank:{-1.f,1.f}){
        const Point end=bank<0?crossing.a:crossing.b;
        const Point junction{35*bank,end.z};
        roads.push_back({end,junction,1.36f});
      }
    }
    for(int n=0;n<settings.count();++n){
      const District d(regions[n]);
      roads.push_back({d.at(3,.84f),d.at(11,0),1.22f});
      roads.push_back({d.at(11,0),d.at(29,0),1.11f});
      way(d.at(29,0),quayPost(regions[n]),.94f);
    }
    // The crossing never moves with the seed. Old towpaths fork before
    // each bend and climb away from the flood plain at the widest loops.
    for(float bank:{-1.f,1.f}){
      Point post{35*bank,-16.f};
      Point bend{(bank<0?52.f:39.f)*bank,-63.f};
      way({35*bank,-106},bend,.93f);
      way(bend,post,.93f);
      way(post,riverPost(bank),.87f);
      way(post,{44*bank,27},.94f);
      way({44*bank,27},{35*bank,66},.94f);
      way({35*bank,66},{52*bank,101},.91f);
      way({52*bank,101},{92*bank,120},.8f);
      way({35*bank,-106},{61*bank,-168},.91f);
      way({61*bank,-168},{82*bank,-249},.76f);
    }
    return roads;
  }
  for(int n=0;n<settings.count();++n){
    District d(regions[n]);
    // Stay on the axis through the full gate survey, including the
    // deeper Frontier stockade. Ease into a diagonal descent only once
    // carts have cleared both the palisade and the roadside deposits.
    Point gateway=d.at(settings.map==Map::Frontier?30.f:22.f,0);
    roads.push_back({d.at(3,.84f),d.at(11,0),1.22f});
    roads.push_back({d.at(11,0),gateway,1.01f});
    Point corner=gateway+d.forward*5.f;
    Point end=corner-corner.unit()*5.f;
    Point a=gateway;
    for(int i=1;i<=3;++i){
      float t=i/3.f,s=1.f-t;
      Point b=gateway*(s*s)+corner*(2.f*t*s)+end*(t*t);
      roads.push_back({a,b,1.06f});
      a=b;
    }
    way(end,{0,0},1.06f);
  }
  // The long road meanders differently in every match. Branch from a
  // real junction even in a four-way valley, where no road runs due east.
  const auto trunk=roads.size();
  auto spur=[&](Point post){
    Point junction{};
    for(size_t n=0;n<trunk;++n){
      Point at=roads[n].closest(post);
      if((at-post).sq()<(junction-post).sq())junction=at;
    }
    way(post,junction,.87f);
  };
  if(settings.map==Map::Crossroads){
    for(float x:{-24.f,24.f})for(float z:{-12.f,12.f})spur({x,z});
  }else{
    way({0,-31},{0,0},.96f);
    if(settings.count()!=3)way({0,31},{0,0},.96f);
    else if(settings.map!=Map::Frontier)spur({0,31});
  }
  if(settings.map!=Map::Frontier){
    for(int n=0;n<settings.count();++n)spur(wayhouse(regions[n]));
  }
  // Beyond the crossroads, two old caravan tracks leave the valley.
  // Bends vary with the seed. Nothing here reveals a player-built street.
  for(float end:{-1.f,1.f}){
    if(settings.count()==3&&end>0)continue;
    Point exit{end*31.f,end*(edge-5)};
    Point fork{end*(74.f+dice.spread(12)),end*158.f};
    Point post=settings.map==Map::Crossroads?Point{end*24.f,end*12.f}:Point{0,end*31};
    way(post,fork,.88f);
    way(fork,exit,.76f);
  }
  return roads;
}

void hinterland(World& w){
  const auto& config=w.config;
  const bool established=w.managed&&config.map==Map::Frontier;
  if(config.map==Map::Estuary){
    for(float bank:{-1.f,1.f})w.spawn(Post,-1,riverPost(bank));
  }else if(config.map==Map::Crossroads){
    for(float x:{-24.f,24.f})for(float z:{-12.f,12.f})w.spawn(Post,-1,{x,z});
  }else{
    w.spawn(Post,-1,{0,-31});
    w.spawn(Post,-1,{0,established&&config.count()==3?0.f:31.f});
  }
  if(config.map!=Map::Frontier){
    auto starts=config.startingRegions();
    for(int n=0;n<config.count();++n)
      w.spawn(Post,-1,config.map==Map::Estuary?quayPost(starts[n]):wayhouse(starts[n]));
  }
  const auto roads=highways(config);
  // Keep world generation local as the countryside grows. A candidate
  // deposit can only overlap a source in one of nine adjacent cells.
  constexpr int cellSize=8, cells=int(edge*2)/cellSize;
  auto index=[](float x){return std::clamp(int((x+edge)/cellSize),0,cells-1);};
  std::vector<std::vector<int>> patches(cells*cells);
  auto record=[&](int id){
    if(!id)return;
    auto p=w.objects[id].p;
    patches[index(p.z)*cells+index(p.x)].push_back(id);
  };
  for(int id:w.sources)record(id);
  // Keep the founding commons, the gate and the military approaches
  // passable. A deposit may be in sight of a road but never block it.
  auto spaceFor=[&](Point p,Kind kind){
    const float radius=spec(kind).radius;
    if(clampToMap(p,radius+1)!=p)return false;
    if(config.map==Map::Estuary&&(!landPassage(config,p,radius+1)||onBridge(config,p)))return false;
    for(const auto& side:w.sides)if(side.base){
      const float gap=(p-side.capital).sq();
      if(gap<sq(radius+(established?38.f:27.f)))return false;
      if(!w.managed||gap>sq(80.f))continue;
      const auto& line=perimeter(config);
      const Point parcel=District(side.capital).local(p);
      if(!line.clear(parcel,radius+.75f))return false;
      if(line.borough(parcel)&&parcel.x>line.outer&&std::abs(parcel.z)<(established?23.f:17.f))return false;
    }
    for(const auto& lane:roads)
      if(lane.gap2(p)<sq(radius+lane.width+.57f))return false;
    int x=index(p.x),z=index(p.z);
    for(int j=std::max(0,z-1);j<=std::min(cells-1,z+1);++j)
      for(int i=std::max(0,x-1);i<=std::min(cells-1,x+1);++i)
        for(int key:patches[j*cells+i]){
          const auto& other=w.objects[key];
          if((p-other.p).sq()<sq(radius+other.radius()+.38f))return false;
        }
    return true;
  };
  if(config.map==Map::Ridge){
    // Broken limestone ridges leave central, trading and flanking passes.
    for(float s:{-1.f,1.f})for(int n=-34;n<=34;n++){
      Point p{s*(11+3*steady::sin(n*.37f+s)),n*7.f+3.5f};
      if(std::abs(p.z)<9||(std::abs(p.z)>23&&std::abs(p.z)<38))continue;
      if(spaceFor(p,Crag))record(w.spawn(Crag,-1,p));
    }
  }
  Dice dice{hash(config.seed+uint32_t(config.map)*2134)};
  // Match the size of the country with discoverable stands and outcrops.
  // An elongated stand follows the hills. Individual tree positions are
  // physical harvestable resources, never a second decorative forest.
  for(int n=0;n<10*62;++n){
    const int patch=n%62;
    Kind k=patch<28?Tree:patch<40?Ore:patch<51?Rock:Berries;
    Point centre{dice.spread(edge-7),dice.spread(edge-7)};
    // A Frontier's mines and woodland remain local, exhaustible supplies.
    if(established&&(k==Tree||k==Ore))continue;
    const float bearing=dice()*2*pi;
    const Point line{steady::sin(bearing),steady::cos(bearing)};
    const int count=k==Tree?(config.map==Map::Crossroads?16:10):3;
    for(int j=0;j<count;++j){
      float a=j*2.399963f+.46f*dice(),r=std::sqrt(float(j))*(k==Tree?2.53f:3.86f);
      Point p=centre+line*(1.32f*r*steady::sin(a))+right(line)*(.82f*r*steady::cos(a));
      if(spaceFor(p,k))record(w.spawn(k,-1,p));
    }
  }
  for(int k=0;k<4;++k){
    Point p{(k%2?1.f:-1.f)*5.4f,(k>=2?1.f:-1.f)*5.4f};
    const Kind ore=k%2?Ore:Rock;
    if(spaceFor(p,ore))record(w.spawn(ore,-1,p));
  }
}
} // namespace battle::rts
