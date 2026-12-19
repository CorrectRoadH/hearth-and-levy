#pragma once
#include "rts/actors.hpp"
#include "rts/hydrology.hpp"
#include "terrain.hpp"

namespace battle::rts {
// These permanent, public crossings use the same bank positions as the
// host's road grid. Adaptive abutments meet the land at either end.
inline void drawBridges(Actors& scene,const World& w,int,const Screen& screen){
  for(const auto& span:bridges(w.config)){
    auto visible=[&](Point p){
      if(screen.subject)return screen.inSight(p,5);
      const auto q=screen.project(p);
      const float margin=6*screen.h/screen.cam.view_height;
      return q.x>=-margin&&q.x<=screen.w+margin&&q.z>=-margin&&q.z<=screen.h+margin;
    };
    const float z=span.a.z;
    for(float x=span.a.x;x<span.b.x;x+=3.f){
      if(!visible({x+1.5f,z}))continue;
      float left=heightAt(x,z),right=heightAt(x+3,z);
      Basis bay=shift({x+1.5f,.5f*(left+right),z});
      bay.x.y=(right-left)/3.f;
      const auto label=(int(x)%9==0)?"bridge-elm":"bridge-oak";
      scene.add(scene.art.id(label),bay);
    }
    for(float x:{-18.f,-6.f,6.f,18.f}){
      if(visible({x,z}))scene.add(scene.art.id("bridge-pier"),shift({x,heightAt(x,z),z}));
    }
  }
}
} // namespace battle::rts
