#pragma once
#include "rts/actors.hpp"
#include "rts/hydrology.hpp"

namespace battle::rts {
// Secondary movement belongs to presentation. A change in wave phase
// cannot move the crew in the simulation or affect path clearance.
inline void drawSkiffs(Actors& scene,const World& w,int local,const Screen& screen,float alpha){
  for(auto& craft:w.boats){
    if(craft.stage==Sailing::Fitting)continue;
    if(w.limitedSight(local)&&craft.owner!=local&&w.sight[local].at(craft.p)!=2)continue;
    Point p=craft.prev+(craft.p-craft.prev)*alpha;
    if(screen.subject){
      if(!screen.inSight(p,4.2f))continue;
    }else{
      auto q=screen.project(p,waterLevel+.8f);
      float margin=7.f*screen.h/screen.cam.view_height;
      if(q.x< -margin||q.z< -margin||q.x>screen.w+margin||q.z>screen.h+margin)continue;
    }
    float a=craft.lastHeading+alpha*wrap(craft.heading-craft.lastHeading);
    float time=(w.tick-1+alpha)*tickSeconds;
    float wave=time*2.4f+p.x*.41f+p.z*.26f;
    const auto hull=shift({p.x,waterLevel+.033f*std::sin(wave),p.z})*yaw(a)*
       pitch(.018f*std::cos(wave)) *roll(.025f*std::sin(.7f*wave));
    auto piece=[&](const char* name,Basis root){scene.add(scene.art.id(name),root);};
    piece("skiff",hull);
    piece("skiff-nets",hull);
    if(craft.cargo)piece("skiff-catch",hull);
    if(craft.afloat()&&w.valid(craft.crew)){
      float phase=(time+.16f*(craft.crew%7))/1.55f;
      scene.drawRower(w.objects[craft.crew],hull,phase-std::floor(phase),craft.rowing());
    }else{
      // Ship both oars along the gunwales. They pivot at the tholes
      // while rowing, but lie across the seats while tied up.
      for(int n:{-1,1})
        piece(n<0?"skiff-left":"skiff-right",hull*shift({n*.39f,.41f,.29f})*yaw(n*pi/2)*roll(n*.14f));
    }
  }
}
} // namespace battle::rts
