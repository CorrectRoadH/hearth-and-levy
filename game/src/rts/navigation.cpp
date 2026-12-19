#include "navigation.hpp"
#include "hydrology.hpp"

namespace battle::rts {
Navigation::Navigation():grid(side*side){heap.reserve(512);rebuild();}
int Navigation::cell(Point p){
  return std::clamp(int(p.x+edge),0,side-1)+side*std::clamp(int(p.z+edge),0,side-1);
}
Point Navigation::centre(int key){return {key%side+.5f-edge,key/side+.5f-edge};}
void Navigation::rebuild(Map map){
  ++version;
  streets=0;
  partitioned=false;
  cartRegions.clear();
  siegeRegions.clear();
  for(int i=0;i<int(grid.size());i++){
    grid[i].blocked=i<side||i>=side*(side-1)||i%side==0||i%side==side-1;
    grid[i].narrow=grid[i].tight=false;
    grid[i].region=0;
    grid[i].lanes=0;
  }
  if(map==Map::Estuary){
    // A fixed, public tide chart. Rebuilding after a tree falls or a
    // road opens touches the banks only, without resampling the river.
    static const auto water=[]{
      Settings s;
      s.map=Map::Estuary;
      std::array<std::vector<int>,3> cells;
      for(int k=0;k<side*side;++k){
        if(!landPassage(s,centre(k),.5f))cells[0].push_back(k);
        else if(!landPassage(s,centre(k),.75f))cells[1].push_back(k);
        else if(!landPassage(s,centre(k),1.03f))cells[2].push_back(k);
      }
      return cells;
    }();
    for(int k:water[0])grid[k].blocked=true;
    for(int k:water[1])grid[k].narrow=true;
    for(int k:water[2])grid[k].tight=true;
  }
}
void Navigation::obstacle(Point p,float radius){
  const float foot=sq(radius+spec(Kind::Worker).radius);
  const float cart=sq(radius+spec(Kind::Trader).radius+.03f);
  const float siege=sq(radius+spec(Kind::Ram).radius+.08f);
  int r=int(std::ceil(radius+1)),c=cell(p);
  for(int y=std::max(0,c/side-r);y<=std::min(side-1,c/side+r);y++)
    for(int x=std::max(0,c%side-r);x<=std::min(side-1,c%side+r);x++){
      int q=x+y*side;
      const float d=(centre(q)-p).sq();
      if(d<foot)grid[q].blocked=true;
      else if(d<cart)grid[q].narrow=true;
      else if(d<siege)grid[q].tight=true;
    }
}
bool Navigation::clear(Point p,Passage via)const{return !grid[cell(p)].blocks(via);}
void Navigation::pave(Point a,Point b,float radius,int owner){
  uint8_t mask=uint8_t(owner<0?(1<<players)-1:1<<owner);
  streets|=mask;
  Point delta=b-a;
  float scale=1.f/std::max(.0001f,delta.sq());
  const float tread=std::max(.76f,radius*.82f), verge=tread+.67f;
  int lo=cell({std::min(a.x,b.x)-verge,std::min(a.z,b.z)-verge});
  int hi=cell({std::max(a.x,b.x)+verge,std::max(a.z,b.z)+verge});
  for(int z=lo/side;z<=hi/side;++z)for(int x=lo%side;x<=hi%side;++x){
    int key=z*side+x;
    Point v=centre(key)-a;
    float gap=(v-delta*std::clamp(dot(v,delta)*scale,0.f,1.f)).sq();
    if(gap<=sq(verge))grid[key].lanes|=uint8_t(mask<<4);
    if(gap<=sq(tread))grid[key].lanes|=mask;
  }
}
bool Navigation::follows(Point p,int owner)const{
  return owner>=0&&owner<players&&(grid[cell(p)].lanes&(1<<owner));
}
float Navigation::walkingCost(Point a,Point b,uint8_t lanes)const{
  const float metres=distance(a,b);
  const int samples=1+int(metres*1.4f);
  Point delta=(b-a)*(1.f/samples),p=a+delta*.5f;
  int weight=0;
  for(int i=0;i<samples;++i,p=p+delta){
    const uint8_t road=grid[cell(p)].lanes;
    weight+=road&lanes?10:road&(lanes<<4)?12:15;
  }
  return metres*weight/samples;
}
bool Navigation::shortcut(Point a,Point corner,Point b,uint8_t lanes,Passage via)const{
  if(!straight(a,b,via))return false;
  if(!lanes)return true;
  // Remove stair steps but keep a beneficial bend around a field.
  return walkingCost(a,b,lanes)<=walkingCost(a,corner,lanes)+walkingCost(corner,b,lanes)+1.6f;
}
bool Navigation::straight(Point a,Point b,Passage via)const{
  // Visit each tile crossed by the segment. Sampling a few points per
  // metre can miss a clipped corner, leaving the walker pressing into
  // the same doorway on every attempted shortcut.
  int at=cell(a);
  const int end=cell(b);
  if(grid[at].blocks(via))return false;
  if(at==end)return true;
  const auto delta=b-a;
  const int dx=delta.x>0?1:-1,dz=delta.z>0?side:-side;
  const float ax=std::abs(delta.x),az=std::abs(delta.z);
  const auto middle=centre(at);
  float x=dx>0?middle.x+.5f-a.x:a.x-middle.x+.5f;
  float z=dz>0?middle.z+.5f-a.z:a.z-middle.z+.5f;
  while(at!=end){
    if(at%side==end%side){at+=dz;z+=1;}
    else if(at/side==end/side){at+=dx;x+=1;}
    else if(x*az<z*ax){at+=dx;x+=1;}
    else if(z*ax<x*az){at+=dz;z+=1;}
    else{
      if(grid[at+dx].blocks(via)||grid[at+dz].blocks(via))return false;
      at+=dx+dz;x+=1;z+=1;
    }
    if(grid[at].blocks(via))return false;
  }
  return true;
}
int Navigation::nearest(Point p,Passage via)const{
  int c=cell(p);
  if(!grid[c].blocks(via))return c;
  int best=-1;
  float d=1e9f;
  for(int r=1;r<16;r++){
    for(int z=std::max(0,c/side-r);z<=std::min(side-1,c/side+r);z++)
      for(int x=std::max(0,c%side-r);x<=std::min(side-1,c%side+r);x++){
        int i=x+z*side;
        float ds=(centre(i)-p).sq();
        if(!grid[i].blocks(via) && ds<d){best=i;d=ds;}
      }
    if(d<sq(float(r)-.5f))break;
  }
  return best;
}
// Only a completed, unsuccessful search proves disconnection. Until then,
// or after the next layout change, allow the ordinary route to a gate.
bool Navigation::separated(Point from,Point goal,Passage via)const{
  const auto& regions=via==Passage::Siege?siegeRegions:cartRegions;
  const bool wide=via!=Passage::Foot&&!regions.empty();
  if(!partitioned&&!wide)return false;
  int a=cell(from),b=cell(goal);
  // Blocked cells never belong to a flood fill. A failed search from
  // inside the town can leave the outside army and the centre of its
  // target tower both unlabelled. Compare their walkable approaches.
  if(grid[a].blocks(via))a=nearest(from,via);
  if(grid[b].blocks(via))b=nearest(goal,via);
  return a>=0&&b>=0&&(grid[a].region!=grid[b].region||(wide&&regions[a]!=regions[b]));
}
Point Navigation::stagingPoint(Point from,Point goal,Passage via)const{
  // Trace back from the destination to a reachable tile. This reveals no
  // entity behind the fog. The watch still needs sight to attack a wall.
  const int src=nearest(from,via);
  if(src<0)return from;
  const auto& regions=via==Passage::Siege?siegeRegions:cartRegions;
  const bool wide=via!=Passage::Foot&&!regions.empty();
  auto delta=from-goal;
  const int steps=1+int(std::max(std::abs(delta.x),std::abs(delta.z))*2.f);
  for(int i=0;i<steps;++i){
    int key=cell(goal+delta*(float(i)/steps));
    if(!grid[key].blocks(via)&&grid[key].region==grid[src].region&&
       (!wide||regions[key]==regions[src]))return centre(key);
  }
  return from;
}
bool Navigation::find(Point start,Point goal,Route& route,int resident,Passage via){
  ++searches;
  route.corners.clear();
  route.lanes=resident>=0&&resident<players&&(goal-start).sq()>sq(4.5f)
    ?uint8_t(streets&(1<<resident)):0;
  route.goal=goal;
  route.revision=version;
  int src=nearest(start,via),dst=nearest(goal,via);
  if(src<0||dst<0)return false;
  Point end=clear(goal,via)?goal:centre(dst);
  if(src==dst||(straight(start,end,via)&&(!route.lanes||
      walkingCost(start,end,route.lanes)<=distance(start,end)*10.8f))){
    route.corners.push_back(end);
    return true;
  }
  if(grid[src].region!=grid[dst].region)return false;
  auto& regions=via==Passage::Siege?siegeRegions:cartRegions;
  if(via!=Passage::Foot&&!regions.empty()&&regions[src]!=regions[dst])return false;
  if(++stamp==0x7fffffff){for(auto& c:grid)c.tag=0;stamp=1;}
  auto heuristic=[&](int q){
    int x=std::abs(q%side-dst%side),z=std::abs(q/side-dst/side);
    return 10*std::max(x,z)+4*std::min(x,z);
  };
  heap.clear();
  auto push=[&](int q,int cost,int prev){
    grid[q].tag=stamp;grid[q].g=cost;grid[q].back=int16_t(prev-q);
    heap.push_back({q,cost+heuristic(q),cost});
    std::push_heap(heap.begin(),heap.end());
  };
  push(src,0,src);
  constexpr int dx[]{-1,1,0,0, -1,1,-1,1},dz[]{0,0,-1,1, -1,-1,1,1};
  while(!heap.empty()){
    std::pop_heap(heap.begin(),heap.end());
    auto item=heap.back();heap.pop_back();
    int q=item.key;
    if(q==dst){
      route.corners.push_back(end);
      // A corner is needed only when the walk direction changes. Short cuts
      // across several successive bends are tested once on arrival.
      int last=0;
      for(int k=dst;k!=src;k+=grid[k].back){
        int dir=-grid[k].back;
        if(last && dir!=last)route.corners.push_back(centre(k));
        last=dir;
      }
      // A* proves the centre-to-centre path. The actual position and
      // entrance may sit on opposite edges of those two cells.
      const auto first=route.corners.size()==1?centre(src):route.corners[1];
      if(!straight(first,end,via))
        route.corners.insert(route.corners.begin()+1,centre(dst));
      if(!straight(start,route.corners.back(),via))route.corners.push_back(centre(src));
      while(route.lanes&&route.corners.size()>1&&
            shortcut(start,route.corners.back(),route.corners[route.corners.size()-2],route.lanes,via))
        route.corners.pop_back();
      return true;
    }
    if(grid[q].tag==-stamp || item.cost!=grid[q].g)continue;
    ++visits;
    grid[q].tag=-stamp;
    for(int k=0;k<8;k++){
      int r=q+dx[k]+side*dz[k];
      const auto& neighbour=grid[r];
      if(neighbour.blocks(via)||neighbour.tag==-stamp)continue;
      if(k>=4 && (grid[q+dx[k]].blocks(via)||grid[q+side*dz[k]].blocks(via)))continue;
      int cost=item.cost+(k>=4?14:10);
      if(route.lanes&&!(neighbour.lanes&route.lanes))
        cost+=(neighbour.lanes&(route.lanes<<4))?(k>=4?3:2):(k>=4?7:5);
      if(neighbour.tag!=stamp || cost<neighbour.g)push(r,cost,q);
    }
  }
  // An exhausted search visited the entire reachable region. Reuse that
  // proof for the rest of the formation until a wall or terrain change.
  // A cart's failed search says nothing about narrower footpaths.
  if(via==Passage::Foot){
    partitioned=true;
    for(auto& c:grid)if(c.tag==-stamp)c.region=uint32_t(src+1);
  }else{
    regions.resize(grid.size());
    for(size_t i=0;i<grid.size();++i)if(grid[i].tag==-stamp)regions[i]=uint32_t(src+1);
  }
  return false;
}
} // namespace battle::rts
