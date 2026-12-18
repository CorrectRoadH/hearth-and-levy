#pragma once
#include "rules.hpp"

namespace battle::rts {

// Work buffers are retained between searches. Cells are tagged rather than
// cleared for each request. A path stores the corners in reverse order.
struct Route {
  std::vector<Point> corners;
  Point goal{};
  int revision=-1, retry=0;
  void clear(){corners.clear();revision=-1;}
};

class Navigation {
 public:
  Navigation();
  void obstacle(Point p,float r);
  void rebuild();
  int revision() const{return version;}
  bool clear(Point p)const;
  bool straight(Point a,Point b)const;
  bool find(Point start, Point goal, Route& result);
  uint64_t searches=0, visits=0;
 private:
  static constexpr int side=int(edge*2);
  struct Cell {int tag=0,prev=0,g=0; bool blocked=false;};
  struct Visit {int key,score,cost; bool operator<(const Visit& b) const{
    return score!=b.score?score>b.score:cost<b.cost;
  }};
  int version=0,stamp=0;
  std::vector<Cell> grid;
  std::vector<Visit> heap;
  static int cell(Point p);
  static Point centre(int key);
  int nearest(Point goal) const;
};

class Neighbours {
 public:
  static constexpr int side=40;
  void reset(size_t n){head.fill(-1);next.resize(n);}
  void add(int id,Point p){
    auto& h=head[x(p.x)+side*x(p.z)];
    next[id]=h;
    h=id;
  }
  template<class F>void around(Point p,float radius,F f)const{
    const int x0=x(p.x-radius),x1=x(p.x+radius),z0=x(p.z-radius),z1=x(p.z+radius);
    for(int j=z0;j<=z1;j++)for(int i=x0;i<=x1;i++)
      for(int id=head[i+j*side];id>=0;id=next[id])f(id);
  }
 private:
  static int x(float v){return std::clamp(int((v+edge)*.25f),0,side-1);}
  std::array<int,side*side> head{};
  std::vector<int> next;
};
} // namespace battle::rts
