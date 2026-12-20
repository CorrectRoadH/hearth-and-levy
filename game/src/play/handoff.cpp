#include "handoff.hpp"
#include "terrain.hpp"

namespace battle::rts {
namespace {
// A road between houses needs a steeper approach than an open field.
// Use only geometry the player can see. A hidden fort cannot bend the camera.
float roofClearance(const World& w, int viewer, Point at) {
  float near=0;
  for(int id:w.structures){
    const auto& o=w.objects[id];
    if(!o.alive()||!w.visible(viewer,o)||o.kind==Kind::Farm||o.kind==Kind::Pasture)continue;
    if(!o.complete() && o.progress()<.22f)continue;
    if(w.limitedSight(viewer) && o.owner!=viewer && w.sight[viewer].at(o.p)!=2)continue;
    const float gap=distance(o.p,at)-o.radius();
    near=std::max(near,1.f-ease((gap-1.f)/(o.kind==Kind::Town?7.5f:4.5f)));
  }
  return near;
}
}

Screen Handoff::frame(const World& w,int viewer,const Screen& control,float alpha,float seconds) {
  const int next=control.subject;
  if(next&&actor!=next){
    reset();
    actor=next;
    gaze=control.lens;
    turn=wrap(gaze.yaw-pi-control.cam.heading*pi*.25f);
    if(w.valid(actor))clearance=roofClearance(w,viewer,w.objects[actor].p);
  }
  if(!actor)return control;
  if(!w.valid(actor)||!w.objects[actor].active()||w.objects[actor].owner!=viewer){
    reset();
    return control;
  }
  const auto& u=w.objects[actor];
  const Point at=u.prev+(u.p-u.prev)*alpha;
  const float floor=heightAt(at.x,at.z);
  if(next){
    // Unwrap successive mouse deltas so crossing north cannot spin the
    // approach a full revolution mid-flight.
    turn+=wrap(control.lens.yaw-gaze.yaw);
    gaze=control.lens;
  }else{
    if(progress>=1.f){
      clearance=roofClearance(w,viewer,at);
      turn=wrap(gaze.yaw-pi-control.cam.heading*pi*.25f);
    }
    gaze.eye[0]=at.x;gaze.eye[1]=floor+eyeHeight(u);gaze.eye[2]=at.z;
  }
  progress=std::clamp(progress+std::clamp(seconds,0.f,.065f)/(next?.69f:-.55f),0.f,1.f);
  if(progress<=0.f){reset();return control;}
  if(progress>=1.f)return control;

  Screen shot=control;
  const float pivot=floor+1.19f;
  constexpr float join=.25f;
  const float span=std::min(6.7f,control.cam.view_height);
  if(progress<=join){
    const float k=ease(progress/join);
    shot.subject=0;
    auto& cam=shot.cam;
    // Keep far-away selections from sweeping over kilometres of map.
    const Point from{float(cam.target[0]),float(cam.target[2])};
    const Point d=from-at;
    const Point centre=at+d*((1-k)*std::min(1.f,cam.view_height/std::max(.01f,distance(from,at))));
    cam.target[0]=centre.x;
    cam.target[1]=std::lerp(float(cam.target[1]),pivot,k);
    cam.target[2]=centre.z;
    cam.view_height=std::lerp(cam.view_height,span,k);
    return shot;
  }

  // Match the orthographic scale and orientation at the resident's plane.
  // Then dolly down at decreasing speed, keeping the head in frame until
  // the camera passes the shoulder. In a lane the approach clears roofs.
  shot.subject=actor;
  const float t=(progress-join)/(1-join);
  constexpr float narrow=.418f, slope=-.61547971f;
  const float distance0=span/(2*std::tan(.5f*narrow));
  const float boom=distance0*std::expm1(4.3f*(1-ease(t)))/std::expm1(4.3f);
  const float arc=ease((t-.026f)/.73f);
  const float seat=ease((t-.33f)/.60f);
  auto& lens=shot.lens;
  lens.vertical_fov=std::lerp(narrow,gaze.vertical_fov,ease(t/.87f));
  lens.yaw=gaze.yaw-turn*(1-arc);
  const float dive=std::lerp(slope,-1.46f,clearance*ease(t/.31f));
  lens.pitch=std::lerp(dive,gaze.pitch,seat);
  const float rise=std::min(lens.pitch,-.1f);
  const float back=boom*std::cos(rise);
  lens.eye[0]=std::lerp(double(at.x),gaze.eye[0],seat)-back*std::sin(lens.yaw);
  lens.eye[2]=std::lerp(double(at.z),gaze.eye[2],seat)-back*std::cos(lens.yaw);
  lens.eye[1]=std::lerp(double(pivot),gaze.eye[1],seat)-boom*std::sin(rise);
  // Pass high over the right shoulder. Let the head and hat leave the
  // frustum before switching from the world rig to its foreground hands.
  const float shoulder=ease((t-.30f)/.39f)*(1-ease((t-.753f)/.247f));
  lens.eye[0]-=.586f*std::cos(lens.yaw)*shoulder;
  lens.eye[2]+=.586f*std::sin(lens.yaw)*shoulder;
  lens.eye[1]+=.461f*shoulder;
  shot.external=t<.799f;
  shot.lowerHands=1-ease((t-.757f)/.239f);
  return shot;
}
} // namespace battle::rts
