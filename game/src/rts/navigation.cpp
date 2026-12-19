#include "navigation.hpp"

namespace battle::rts {
Navigation::Navigation():grid(side*side){heap.reserve(512);rebuild();}
int Navigation::cell(Point p){
  return std::clamp(int(p.x+edge),0,side-1)+side*std::clamp(int(p.z+edge),0,side-1);
}
Point Navigation::centre(int key){return {key%side+.5f-edge,key/side+.5f-edge};}
void Navigation::rebuild(){
  ++version;
  for(int i=0;i<int(grid.size());i++){
    grid[i].blocked=i<side||i>=side*(side-1)||i%side==0||i%side==side-1;
    grid[i].region=0;
  }
}
void Navigation::obstacle(Point p,float radius){
  int r=int(std::ceil(radius+1)),c=cell(p);
  for(int y=std::max(0,c/side-r);y<=std::min(side-1,c/side+r);y++)
    for(int x=std::max(0,c%side-r);x<=std::min(side-1,c%side+r);x++){
      int q=x+y*side;
      if((centre(q)-p).sq()<sq(radius+.32f))grid[q].blocked=true;
    }
}
bool Navigation::clear(Point p)const{return !grid[cell(p)].blocked;}
bool Navigation::straight(Point a,Point b)const{
  Point delta=b-a;
  const int steps=1+int(std::max(std::abs(delta.x),std::abs(delta.z))*2.5f);
  for(int k=1;k<=steps;k++) if(!clear(a+delta*(float(k)/steps)))return false;
  return true;
}
int Navigation::nearest(Point p)const{
  int c=cell(p);
  if(!grid[c].blocked)return c;
  int best=-1;
  float d=1e9f;
  for(int r=1;r<16;r++){
    for(int z=std::max(0,c/side-r);z<=std::min(side-1,c/side+r);z++)
      for(int x=std::max(0,c%side-r);x<=std::min(side-1,c%side+r);x++){
        int i=x+z*side;
        float ds=(centre(i)-p).sq();
        if(!grid[i].blocked && ds<d){best=i;d=ds;}
      }
    if(d<sq(float(r)-.5f))break;
  }
  return best;
}
// Only a completed, unsuccessful search proves disconnection. Until then,
// or after the next layout change, allow the ordinary route to a gate.
bool Navigation::separated(Point from,Point goal)const{
  int a=cell(from),b=cell(goal);
  if(!grid[a].region&&!grid[b].region)return false;
  if(grid[a].blocked)a=nearest(from);
  if(grid[b].blocked)b=nearest(goal);
  return a>=0&&b>=0&&grid[a].region!=grid[b].region;
}
Point Navigation::stagingPoint(Point from,Point goal)const{
  // Trace back from the destination to a reachable tile. This reveals no
  // entity behind the fog. The watch still needs sight to attack a wall.
  const int src=nearest(from);
  if(src<0)return from;
  auto delta=from-goal;
  const int steps=1+int(std::max(std::abs(delta.x),std::abs(delta.z))*2.f);
  for(int i=0;i<steps;++i){
    int key=cell(goal+delta*(float(i)/steps));
    if(!grid[key].blocked&&grid[key].region==grid[src].region)return centre(key);
  }
  return from;
}
bool Navigation::find(Point start,Point goal,Route& route){
  ++searches;
  route.corners.clear();
  route.goal=goal;
  route.revision=version;
  int src=nearest(start),dst=nearest(goal);
  if(src<0||dst<0)return false;
  Point end=clear(goal)?goal:centre(dst);
  if(src==dst||straight(start,end)){
    route.corners.push_back(end);
    return true;
  }
  if(grid[src].region!=grid[dst].region)return false;
  if(++stamp==0x7fffffff){for(auto& c:grid)c.tag=0;stamp=1;}
  auto heuristic=[&](int q){
    int x=std::abs(q%side-dst%side),z=std::abs(q/side-dst/side);
    return 10*std::max(x,z)+4*std::min(x,z);
  };
  heap.clear();
  auto push=[&](int q,int cost,int prev){
    grid[q].tag=stamp;grid[q].g=cost;grid[q].prev=prev;
    heap.push_back({q,cost+heuristic(q),cost});
    std::push_heap(heap.begin(),heap.end());
  };
  push(src,0,-1);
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
      for(int k=dst;k!=src;k=grid[k].prev){
        int dir=k-grid[k].prev;
        if(last && dir!=last)route.corners.push_back(centre(k));
        last=dir;
      }
      if(!clear(start))route.corners.push_back(centre(src));
      return true;
    }
    if(grid[q].tag==-stamp || item.cost!=grid[q].g)continue;
    ++visits;
    grid[q].tag=-stamp;
    for(int k=0;k<8;k++){
      int r=q+dx[k]+side*dz[k];
      const auto& neighbour=grid[r];
      if(neighbour.blocked||neighbour.tag==-stamp)continue;
      if(k>=4 && (grid[q+dx[k]].blocked||grid[q+side*dz[k]].blocked))continue;
      int cost=item.cost+(k>=4?14:10);
      if(neighbour.tag!=stamp || cost<neighbour.g)push(r,cost,q);
    }
  }
  // An exhausted search visited the entire reachable region. Reuse that
  // proof for the rest of the formation until a wall or terrain change.
  for(auto& c:grid)if(c.tag==-stamp)c.region=uint16_t(src+1);
  return false;
}
} // namespace battle::rts
