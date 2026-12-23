#pragma once
#include "people/kinematics.hpp"
#include "rts/actors.hpp"
#include "rts/loadouts.hpp"

namespace battle::rts {
// A yoke shared by the two pullers, and a fixed rear rail for the
// driver. Feet follow distance travelled, including while the carriage
// is slowing down. Both feet plant at the start of a striking cycle.
inline iso_crowd_instance ramPose(const Motion& motion,Basis frame,int place,
                                const Stride& wheels,float thrust,float lift){
  using enum Joint;
  iso_crowd_instance pose{};
  pose.seed=motion.seed;
  const float size=motion.scale();
  const float phase=2*pi*(2*wheels.phase+.38f*place);
  const float gait=wheels.amount;
  const float reach=place==2?0:thrust;
  const float x=place==2?0.f:(place?.413f:-.413f);
  const float z=place==2?-1.554f:-.006f+.46f*reach;
  const float stride=std::sin(phase)*gait;
  const float lean=.20f+.43f*reach+.069f*gait;
  const auto root=scaled(frame*shift({x,0,z}),size,size,size);
  auto put=[&](Joint j,Basis b){writePose(pose.joints[unsigned(j)],root*b);};
  const Basis hips=shift({.019f*stride,.871f-.025f*stride*stride,0})*yaw(-.078f*stride);
  const Basis torso=shift(hips.p)*pitch(lean)*yaw(-.046f*stride);
  put(Hips,hips);
  put(Torso,torso);
  put(Head,shift(torso.at({0,.661f,.015f}))*pitch(.06f-.72f*lean));
  put(Mantle,shift(torso.at({0,.474f,-.127f}))*pitch(lean));
  for(int side:{-1,1}){
    const bool left=side>0;
    V hip=hips.at({side*.099f,0,0});
    const float raised=std::max(0.f,side*std::cos(phase))*gait;
    V foot{side*.122f,.068f+.084f*raised,.242f*side*stride-.09f*side*(1-gait)-.41f*reach};
    V knee=bend(hip,foot,{side*.102f,.16f,1},.425f);
    put(left?LeftThigh:RightThigh,limb(hip,knee,.435f));
    put(left?LeftShin:RightShin,limb(knee,foot,.415f));
    put(left?LeftFoot:RightFoot,shift(foot)*yaw(side*.11f)*pitch(.14f*raised));

    V shoulder=torso.at({side*.196f,.448f,0});
    const float railY=place==2?1.113f:1.114f+lift;
    const float railZ=place==2?-1.157f:.4f+reach;
    V wrist=V{side*.173f,railY+.024f,railZ-z-.052f}*(1.f/size);
    V elbow=bend(shoulder,wrist,{side*.45f,-.71f,-1},.337f);
    put(left?LeftArm:RightArm,limb(shoulder,elbow,.34f));
    put(left?LeftForearm:RightForearm,limb(elbow,wrist,.34f));
  }
  return pose;
}

inline void drawRams(Actors& scene,const World& w,int local,const Screen& screen,float alpha){
  for(int id:w.actors){
    const auto& ram=w.objects[id];
    if(ram.kind!=Kind::Ram||!ram.active()||!w.visible(local,ram))continue;
    const Point p=ram.prev+(ram.p-ram.prev)*alpha;
    if(screen.subject){
      if(!screen.inSight(p,3.6f))continue;
    }else{
      const auto q=screen.project(p);
      const float margin=5.f*screen.h/screen.cam.view_height;
      if(q.x< -margin||q.z< -margin||q.x>screen.w+margin||q.z>screen.h+margin)continue;
    }
    const float heading=ram.lastAngle+alpha*wrap(ram.angle-ram.lastAngle);
    const auto forward=Point{std::sin(heading),std::cos(heading)};
    const auto across=Point{forward.z,-forward.x};
    auto bed=[&](Point dim){return heightAt(p.x+dim.x,p.z+dim.z);};
    const float front=bed(forward*1.1f),rear=bed(forward*(-1.1f));
    const float right=bed(across*.87f),left=bed(across*(-.87f));
    const auto frame=shift({p.x,(front+rear+left+right)*.25f,p.z})*yaw(heading)*
                     pitch(std::atan2(rear-front,2.2f))*roll(std::atan2(right-left,1.74f));
    const auto wheels=ram.lastStride.between(ram.stride,alpha);
    const float differential=ram.lastStride.run*2*pi+alpha*wrap((ram.stride.run-ram.lastStride.run)*2*pi);
    const auto dye=scene.dyes[ram.owner];
    scene.add(scene.art.id("ram-frame"),frame,dye);
    for(float x:{-.879f,.879f})for(float z:{-1.1f,1.1f})
      scene.add(scene.art.id("ram-wheel"),frame*shift({x,.34f,z})*
                pitch(wheels.phase*2*pi+(x<0?differential:-differential)));
    // Hit on the actual host contact tick. The return has a shorter
    // rebound than the draw. The slings impose a constant-radius arc.
    float turn=.016f*wheels.amount*std::sin(4*pi*wheels.phase);
    if(ram.swing>=0){
      const int period=ram.cooldown();
      const float t=(w.tick-1+alpha-ram.swing)/period;
      const float hit=float(int(period*contact))/period;
      turn=-.405f*ease(t/.307f)+1.08f*ease((t-.307f)/(hit-.307f))
           -.781f*ease((t-hit)/.208f)+.106f*ease((t-hit-.208f)/(.792f-hit));
    }
    const float thrust=.84f*std::sin(turn),lift=.84f*(1-std::cos(turn));
    scene.add(scene.art.id("ram-beam"),frame*shift({0,1.08f+lift,thrust}));
    for(float z:{-.72f,.72f})scene.add(scene.art.id("ram-sling"),frame*shift({0,1.92f,z})*pitch(-turn));
    // Only the owner's view knows the occupants. Opponents see an
    // anonymous detail, dressed from the public livery of the carriage.
    std::array<const Object*,3> aboard{};
    int n=0;
    if(ram.owner==local)for(int key:w.actors){
      const auto& u=w.objects[key];
      if(u.owner==local&&u.alive()&&u.inside==id&&n<3)aboard[n++]=&u;
    }
    for(int place=0;place<3;++place){
      const auto* u=aboard[place];
      auto appearance=u?u->appearance:hash(ram.appearance+place*313);
      if(!u)while(!people::canWearArmour(people::bodyFor(appearance)))appearance+=65537u;
      auto person=people::Person::generate(appearance);
      Motion motion;
      person.fit(motion);
      auto kit=loadout(Kind::Guard,w.faction(ram.owner),int(appearance&32767));
      if(u)wear(kit,*u,w.faction(u->owner),u->arms,false);
      kit.gear={};
      kit.clothes.standard=false;
      kit.clothes.cloak=people::Cloak::None;
      const auto pose=ramPose(motion,frame,place,wheels,thrust,lift);
      scene.characters.compose(person,kit,motion,frame,1,0,place,dye,scene.poses.emplace_back(),
                               scene.pieces,nullptr,nullptr,&pose);
    }
  }
}
} // namespace battle::rts
