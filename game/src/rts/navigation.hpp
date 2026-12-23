#pragma once
#include "rules.hpp"
#include <limits>

namespace battle::rts {

// Work buffers are retained between searches. Cells are tagged rather than
// cleared for each request. A path stores the corners in reverse order.
struct Route {
  std::vector<Point> corners;
  Point goal{};
  int revision=-1, retry=0;
  uint8_t lanes=0;
  void clear(){corners.clear();revision=-1;}
};

// A handcart can use lanes too narrow for an assault carriage.
enum class Passage : uint8_t { Foot, Cart, Siege };

class Navigation {
 public:
  Navigation();
  void obstacle(Point p,float r);
  void rebuild(Map map=Map::Plains);
  int revision() const{return version;}
  bool clear(Point p,Passage via=Passage::Foot)const;
  static bool coversLanding(Point obstacle,float radius,Point landing){
    // Movement tests the centre of the occupied cell, even when the
    // actual threshold is close to a corner.
    return (centre(cell(landing))-obstacle).sq()<sq(radius+spec(Kind::Worker).radius);
  }
  bool straight(Point a,Point b,Passage via=Passage::Foot)const;
  void pave(Point from,Point to,float radius,int owner=-1);
  bool follows(Point p,int owner)const;
  bool shortcut(Point start,Point corner,Point end,uint8_t lanes,Passage via=Passage::Foot)const;
  bool separated(Point from,Point goal,Passage via=Passage::Foot)const;
  Point stagingPoint(Point from,Point goal,Passage via=Passage::Foot)const;
  bool find(Point start,Point goal,Route& result,int resident=-1,Passage via=Passage::Foot);
  uint64_t searches=0, visits=0;
 private:
  static constexpr int side=int(edge*2);
  static_assert(side+1<=std::numeric_limits<int16_t>::max());
  // One bit per town for the road and one for its shoulder. Rights-of-way
  // are public. The hidden streets of a rival are not a navigation hint.
  struct Cell {
    int tag=0,g=0;
    uint32_t region=0;
    // The predecessor is always one of the adjacent eight cells. Store an
    // offset so region IDs can cover the full map in the same 16 bytes.
    int16_t back=0;
    uint8_t lanes=0;
    bool blocked:1=false,narrow:1=false,tight:1=false;
    bool blocks(Passage via)const{
      return blocked||(via!=Passage::Foot&&narrow)||(via==Passage::Siege&&tight);
    }
  };
  static_assert(sizeof(Cell)==16);
  static_assert(players<=4);
  uint8_t streets=0;
  bool partitioned=false;
  struct Visit {int key,score,cost; bool operator<(const Visit& b) const{
    return score!=b.score?score>b.score:cost!=b.cost?cost<b.cost:key>b.key;
  }};
  int version=0,stamp=0;
  std::vector<Cell> grid;
  // Allocate each only on failure. A failed siege route is no evidence
  // that the same lane is closed to carts or to pedestrians.
  std::vector<uint32_t> cartRegions,siegeRegions;
  std::vector<Visit> heap;
  static int cell(Point p);
  static Point centre(int key);
  int nearest(Point goal,Passage via=Passage::Foot)const;
  float walkingCost(Point a,Point b,uint8_t lanes)const;
};

class Neighbours {
 public:
  static constexpr int side=int(edge/2); // four metres per bucket
  Neighbours():buckets(side*side){}
  // Static resources and moving objects never share an ID. Give each
  // bucket two independent chains without changing the contact radius.
  void reset(size_t n,bool terrainChanged=true){
    if(terrainChanged)std::ranges::fill(buckets,Bucket{});
    else for(int at:occupied){
      auto& b=buckets[at];
      b.head=0;
      b.radius=0;
    }
    occupied.clear();
    next.resize(n);
    extent=0;
  }
  void addTerrain(int id,Point p){
    auto& head=buckets[x(p.x)+side*x(p.z)].terrain;
    next[id]=head;
    head=uint16_t(id);
  }
  void add(int id,Point p,float radius){
    const int at=x(p.x)+side*x(p.z);
    auto& bucket=buckets[at];
    if(!bucket.head)occupied.push_back(at);
    next[id]=bucket.head;
    bucket.head=uint16_t(id);
    bucket.radius=std::max(bucket.radius,radius);
    extent=std::max(extent,radius);
  }
  template<class F>void around(Point p,float radius,F f)const{
    scan(p,radius,&Bucket::head,f);
  }
  template<class F>void terrainAround(Point p,float radius,F f)const{
    scan(p,radius,&Bucket::terrain,f);
  }
 private:
  static_assert(maxObjects<=65535);
  struct Bucket {uint16_t head=0,terrain=0;float radius=0;};
  template<class F>void scan(Point p,float radius,uint16_t Bucket::*head,F f)const{
    const int x0=x(p.x-radius),x1=x(p.x+radius),z0=x(p.z-radius),z1=x(p.z+radius);
    for(int j=z0;j<=z1;j++)for(int i=x0;i<=x1;i++)
      for(int id=buckets[i+j*side].*head;id;id=next[id])f(id);
  }
 public:
  // A town centre is much wider than a soldier. Reject whole buckets that
  // contain only small, distant neighbours, preserving the iteration order
  // of every potential collision for deterministic separation.
  template<class F>void contacts(Point p,float reach,F f)const{
    float radius=reach+extent;
    const int x0=x(p.x-radius),x1=x(p.x+radius),z0=x(p.z-radius),z1=x(p.z+radius);
    auto gap=[](float v,int cell){return std::max(0.f,std::abs((cell+.5f)*width-edge-v)-width*.5f);};
    for(int j=z0;j<=z1;j++){
      float dz=gap(p.z,j);
      for(int i=x0;i<=x1;i++){
        const auto& bucket=buckets[i+j*side];
        if(!bucket.head||sq(dz)+sq(gap(p.x,i))>sq(reach+bucket.radius))continue;
        for(int id=bucket.head;id;id=next[id])f(id);
      }
    }
  }
 private:
  static constexpr float width=2.f*edge/side;
  static int x(float v){return std::clamp(int((v+edge)/width),0,side-1);}
  std::vector<Bucket> buckets;
  // Reset only buckets touched by moving units and structures last tick.
  // A four-player map has far more empty land than occupied street corners.
  std::vector<int> occupied,next;
  float extent=0;
};
} // namespace battle::rts
