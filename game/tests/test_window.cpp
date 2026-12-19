#include "terrain_window.hpp"
#include "play/overview.hpp"
#include <cstdio>
#include <cstdlib>
using battle::TerrainWindow;
using namespace battle::rts;

namespace {
void check(bool ok, const char *msg) {
  if(ok)return;
  std::fprintf(stderr,"Terrain streaming failed: %s\n",msg);
  std::exit(1);
}
}
void mapOrders(){
  Overview chart;
  constexpr Box map{1159,592,207,207};
  for(int mode=0;mode<3;++mode)for(int x=-256;x<=256;x+=16)
    for(int z=-256;z<=256;z+=16){
      battle::Point at{float(x),float(z)};
      chart.zoom(mode,at);
      check(std::abs(chart.focus.x)+chart.span()*.5f<=edge&&
            std::abs(chart.focus.z)+chart.span()*.5f<=edge,"local map outside world");
      for(int corner=0;corner<4;++corner){
        auto p=map.centre()+battle::Point{corner&1?102.f:-102.f,corner&2?102.f:-102.f};
        auto world=chart.locate(map,p);
        check((p-chart.project(map,world)).sq()<.000001f,"world, patrol or attack point mismatch");
      }
      chart.track({-at.x,-at.z});
      check((chart.locate(map,chart.project(map,{-at.x,-at.z}))+at).sq()<.000001f,"camera after jump");
    }
  battle::Point a{100,800},b{400,200};
  check(!Overview::clip(map,a,b),"spurious camera edge");
  a={1100,660};b={1500,660};
  check(Overview::clip(map,a,b)&&a.x==map.x&&b.x==map.x+map.w,"wrong segment intersection");
}
int main(){
  mapOrders();
  TerrainWindow view;
  constexpr int count=TerrainWindow::width*TerrainWindow::width;
  check(view.live.count()==count && view.arrivals==view.live,"initial upload");
  view.arrivals.reset();
  for(float p:{-16.f,16.f,-19.f,19.f})view.focus(p,-p);
  check(view.arrivals.none(),"oscillation on a boundary");
  view.focus(24.f,0.f);
  check(view.arrivals.count()==TerrainWindow::width,"expected a single strip");
  view.arrivals.reset();
  int steps=0;
  for(float z=-edge;z<=edge;z+=8)
    for(float x=-edge;x<=edge;x+=8){
      auto old=view.live;
      view.focus(x,z);
      check(view.live.count()==count,"lost a tile");
      check(view.arrivals==(view.live&~old),"stale arrival mask");
      for(int xoff:{-1,1})for(int zoff:{-1,1})
        check(view.live[view.tile(x+xoff*30,z+zoff*30)],"observer outside loaded ground");
      for(int i=0;i<TerrainWindow::total;++i)if(view.live[i]){
        int col=view.column(i),row=view.row(i);
        check(col>=view.left&&col<view.left+view.width&&row>=view.back&&row<view.back+view.width,
              "tile outside engine window");
        check(view.tile((col+.5f)*view.metres,(row+.5f)*view.metres)==i,"tile address mismatch");
      }
      ++steps;
      view.arrivals.reset();
    }
  view.focus(-edge,edge);
  view.focus(edge,-edge);
  check(view.live==view.arrivals,"camera jump reused unrelated terrain");
  std::printf("Window visited %d centres with %d tiles on the GPU\n",steps,count);
}
