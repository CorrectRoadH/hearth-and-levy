#pragma once
#include "people/body.hpp"
#include "terrain.hpp"
#include "town/community.hpp"

namespace battle::rts {
// The workshop exports the shoulder, neck, poll, knee and hock pivots in
// metres. All moving parts share the host's travelled distance and heading.
struct SheepPose {
  Basis body, fleece, neck, head;
  V coatColour, faceColour;
  struct Leg { Basis thigh, pastern; };
  std::array<Leg,4> legs;

  SheepPose(const Sheep& a,int tick,float alpha) {
    const auto p=a.prev+(a.p-a.prev)*alpha;
    const float angle=a.previousFacing+wrap(a.facing-a.previousFacing)*alpha;
    const float phase=a.previousGait+wrap(a.gait-a.previousGait)*alpha;
    const float moving=std::lerp(a.previousMoving,a.moving,alpha);
    const float weight=ease(moving);
    const float frame=std::max(0.f,tick-1+alpha);
    const float size=a.size((frame-a.born)/Community::day);
    const float time=frame*tickSeconds;
    const float rhythm=time*(.86f+.26f*random(a.id+71u))+random(a.id+413u)*41;
    const V centre{p.x,heightAt(p.x,p.z),p.z};
    const auto root=scaled(shift(centre)*yaw(angle),size,size,size);
    auto slope=[&](V axis){
      V d=axis*.5f;
      return std::atan((heightAt(p.x+d.x,p.z+d.z)-heightAt(p.x-d.x,p.z-d.z))/size);
    };
    const float bob=.009f*weight*std::sin(2*phase)+.003f*std::sin(2.83f*rhythm);
    body=root*shift({0,bob,0})*pitch(-slope(root.z)+.017f*weight*std::cos(2*phase))*
         roll(slope(root.x)+.025f*weight*std::sin(phase));
    const float wool=a.fleece*.01f;
    const float radius=.79f+.21f*wool;
    fleece=scaled(body*shift({0,.605f*(1-radius),0}),radius,radius,.898f+.102f*wool);
    // An animal keeps its markings after shearing. Tint only wool and hair,
    // never the bare nose, eye, horn, tanned collar or metal fittings.
    const float tone=random(a.id+11u);
    coatColour=tone<.12f?V{.409f,.369f,.334f}:V{.78f+.27f*tone,.711f+.304f*tone,.657f+.383f*tone};
    const float mask=random(a.id+275u);
    faceColour=mask<.26f?V{.28f,.252f,.226f}:mask>.76f?V{1.74f,1.82f,1.97f}:V{.855f,.89f,.96f};

    const float graze=(1-weight)*ease((.59f+std::sin(.811f*rhythm))*.884f);
    const float look=.177f*std::sin(1.379f*rhythm)+.097f*std::sin(.518f*rhythm);
    const auto base=body*shift({0,.612f,.325f})*yaw(look);
    const float idle=-.61f+.049f*std::sin(2.63f*rhythm)+.056f*weight*std::cos(phase*2);
    // Solve grazing on the grass under the muzzle, including slopes.
    float down=.936f;
    float bite=.43f+.032f*std::sin(7*rhythm);
    if(graze>0){
      auto reach=base*pitch(down)*shift({0,0,.422f})*pitch(bite-down);
      auto muzzle=reach.at({0,-.160f,.281f});
      float biteHeight=.017f+.011f*std::sin(6.1f*rhythm);
      down+=std::clamp((muzzle.y-heightAt(muzzle.x,muzzle.z)-biteHeight*size)/(.25f*size),-.325f,.283f);
    }
    float bow=std::lerp(idle,down,graze);
    neck=base*pitch(bow);
    float attention=.069f+.042f*std::sin(2.01f*rhythm);
    head=neck*shift({0,0,.422f})*pitch(std::lerp(attention,bite,graze)-bow)*
         yaw(.125f*std::sin(.953f*rhythm)) * roll(.046f*std::sin(1.427f*rhythm));

    for(int i=0;i<4;++i){
      const bool fore=(i&1)!=0;
      const float side=i<2?-1.f:1.f;
      // Four beats. Each forefoot comes through after its ipsilateral hind.
      float cycle=phase/(2*pi)-i*.25f;
      cycle-=std::floor(cycle);
      float swing=std::max(0.f,(cycle-.62f)/.38f);
      float settle=ease((moving-i*.092f)/.724f);
      float reach=(.31f-cycle+ease(swing))*Sheep::stride*settle;
      float lift=.083f*wave(swing,0,.439f,1)*settle+.046f*wave(settle,0,.5f,1);
      float rest=side*(fore?.022f:-.045f)*(1-settle);
      float x=.126f*side, z=fore?.315f:-.315f;
      V sole=root.at({x,0,z+reach+rest});
      float floor=(heightAt(sole.x,sole.z)-centre.y)/size;
      // The shoulder and hip carry the leg forward. The carpus folds
      // ahead of the foreleg and the hock folds behind the hind leg.
      V start=body.at({x,.517f,z+.226f*reach});
      V rel=start-centre;
      float height=rel.y/size;
      float along=rel.dot(root.z)/(size*size);
      float dz=z+reach+rest-along;
      float dy=height-floor-lift;
      constexpr float lower=.233f;
      float upper=fore?.287f:.292f;
      float length=std::hypot(dy,dz);
      float cosBend=(length*length+lower*lower-upper*upper)/(2*length*lower);
      float bend=std::acos(std::clamp(cosBend,0.f,1.f));
      float flex=std::atan2(-dz,dy)+(fore?bend:-bend);
      // Keep the split hoof on its heel or toe as the fetlock rolls.
      float toe=std::sin(flex);
      float contactHeight=std::max(.058f*toe,-.036f*toe);
      auto foot=shift({x,floor+lift+contactHeight,z+reach+rest})*pitch(flex)*shift({0,lower,0});
      auto d=foot.p-V{x,height,along};
      float aim=std::atan2(-d.z,-d.y)-std::atan2(fore?-.006f:.053f,.287f);
      auto thigh=shift({x,height,along})*pitch(aim);
      float stretch=std::hypot(d.y,d.z)/upper;
      legs[i]={root*scaled(thigh,1,stretch,stretch),root*foot};
    }
  }
};
} // namespace battle::rts
