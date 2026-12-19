#pragma once

#include "rts/extent.hpp"
#include "ui/canvas.hpp"

namespace battle::rts {
// North stays up. Dragging holds the viewed ground steady until the button
// is released, so a single transform also serves move and patrol orders.
struct Overview {
  static constexpr float spans[]{96,224,edge*2};
  int level=0;
  Point focus{};
  float span()const{return spans[level];}

  void frame(Point camera){
    float limit=edge-span()*.5f;
    focus={std::clamp(camera.x,-limit,limit),std::clamp(camera.z,-limit,limit)};
  }
  void zoom(int index,Point camera){
    level=std::clamp(index,0,int(std::size(spans))-1);
    frame(camera);
  }
  void track(Point camera){
    // Let the camera move across town without constantly scrolling the chart.
    float margin=span()*.24f;
    auto offset=camera-focus;
    if(std::max(std::abs(offset.x),std::abs(offset.z))>span()*.5f){
      frame(camera);
      return;
    }
    frame({std::clamp(focus.x,camera.x-margin,camera.x+margin),
           std::clamp(focus.z,camera.z-margin,camera.z+margin)});
  }
  Point project(Box area,Point world)const{
    return area.centre()+(world-focus)*(area.w/span());
  }
  Point locate(Box area,Point p)const{
    auto delta=p-area.centre();
    float half=area.w*.5f;
    return focus+Point{std::clamp(delta.x,-half,half),std::clamp(delta.z,-half,half)}*(span()/area.w);
  }
  static bool clip(Box b,Point& a,Point& c){
    // Intersect the actual segment. Clamping its endpoints separately
    // draws fictitious roads or camera edges along the side of the map.
    float lo=0,hi=1;
    auto axis=[&](float start,float delta,float left,float right){
      if(std::abs(delta)<.00001f)return start>=left&&start<=right;
      float x=(left-start)/delta,y=(right-start)/delta;
      lo=std::max(lo,std::min(x,y));hi=std::min(hi,std::max(x,y));
      return lo<=hi;
    };
    Point d=c-a;
    if(!axis(a.x,d.x,b.x,b.x+b.w)||!axis(a.z,d.z,b.y,b.y+b.h))return false;
    c=a+d*hi;a=a+d*lo;
    return true;
  }
  static Point pin(Box b,Point p,float inset=10){
    auto d=p-b.centre();
    float extent=std::max(std::abs(d.x),std::abs(d.z));
    float limit=b.w*.5f-inset;
    return extent>limit?b.centre()+d*(limit/extent):p;
  }
};
} // namespace battle::rts
