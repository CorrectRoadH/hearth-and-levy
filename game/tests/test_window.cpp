#include "terrain_window.hpp"
#include "play/overview.hpp"
#include "play/map_surface.hpp"
#include <cstdio>
#include <cstdlib>
using battle::TerrainWindow;
using battle::Point;
using battle::heightAt;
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
void terrainOrders(){
  float minBed=1000, maxBed=-1000, grade=0, miss=0,highX=0,highZ=0;
  for(int z=-int(edge);z<=edge;++z)for(int x=-int(edge);x<=edge;++x){
    const float fx=float(x),fz=float(z);
    const float h=heightAt(fx,fz);
    minBed=std::min(minBed,h);
    maxBed=std::max(maxBed,h);
    const float slope=std::hypot(heightAt(fx+1,fz)-h,heightAt(fx,fz+1)-h);
    if(slope>grade){grade=slope;highX=fx;highZ=fz;}
    if(x%4||z%4)continue;
    for(int i=0;i<8;++i){
      const float angle=i*battle::pi*.25f;
      const Point at{fx,fz},toEye{std::sin(angle),std::cos(angle)};
      const float focus=heightAt(fx-23*toEye.x,fz-23*toEye.z)+1.4f;
      const Point plane=at-toEye*((h-focus)*1.41421356f);
      const Point clicked=groundOnRay(nullptr,plane,toEye,focus);
      miss=std::max(miss,std::sqrt((clicked-at).sq()));
    }
  }
  std::printf("Terrain range %.2f to %.2f m, grade %.3f at %.0f %.0f, max cursor error %.4f m\n",
              minBed,maxBed,grade,highX,highZ,miss);
  check(minBed>waterLevel+.28f,"dry terrain fell below sea level");
  check(maxBed-minBed>12.f,"no high ground inside the playable map");
  check(grade<.695f,"hill folds over the isometric camera ray");
  check(miss<.01f,"order displaced from cursor on hillside");
  Settings map;
  map.map=Map::Estuary;
  for(const auto& bridge:bridges(map)){
    for(float x=bridge.a.x;x<bridge.b.x;x+=.5f){
      const Point p{x,bridge.a.z};
      check(std::abs(mapSurface(map,p)-heightAt(p.x,p.z))<.0001f,"bridge dipped under water");
      check(std::abs(heightAt(p.x+3,p.z)-heightAt(p.x,p.z))<.43f,"steep step on bridge");
    }
  }
}

int main(){
  terrainOrders();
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
