#include "people/stride.hpp"
#include <cstdio>
#include <cstdlib>

using namespace battle;
using namespace battle::people;

namespace {
void check(bool ok,const char* why){
  if(!ok){std::fprintf(stderr,"Stride check failed: %s\n",why);std::exit(1);}
}
float lengthOf(V delta){return std::sqrt(delta.dot(delta));}
void sampleCycle(bool female,float speed){
  const float blend=speed>2?1.f:0.f;
  Stride state{.986f,1,blend,1};
  auto last=stridePose(state,female);
  float span=0,lift=0,footStep=0,wristStep=0;
  int landings=0;
  bool airborne=false;
  float cycles=0;
  // Interpolate the actual 20 Hz town clock at the review tool's 60 Hz.
  for(int tick=0;tick<100;++tick){
    auto next=state;
    next.advance(speed*.05f,.05f,1);
    float distance=std::remainder(next.phase-state.phase,1.f);
    cycles+=distance;
    float expected=speed*.05f/(std::lerp(walkLength,runLength,next.run)*next.reach);
    check(std::abs(distance-expected)<.00001f,"feet do not track travelled distance");
    for(int i=1;i<=3;++i){
      auto at=state.between(next,i/3.f);
      auto pose=stridePose(at,female);
      check(at.phase>=0&&at.phase<1,"phase left cycle");
      for(int k=0;k<2;++k){
        auto ankle=pose.ankle[k];
        float angle=pose.pitch[k];
        float floor=.099f*std::cos(angle)+(angle>0?.187f:-.072f)*std::sin(angle);
        check(std::isfinite(ankle.y)&&ankle.y>=floor-.0001f,"heel or toe penetrated ground");
        float clearance=ankle.y-floor;
        lift=std::max(lift,clearance);
        if(k==0){
          // Count one strike after a real swing. Rolling the boot during
          // stance changes the ankle height without leaving the ground.
          if(clearance>.018f)airborne=true;
          if(airborne&&clearance<.006f){++landings;airborne=false;}
        }
        footStep=std::max(footStep,lengthOf(ankle-last.ankle[k]));
        wristStep=std::max(wristStep,lengthOf(pose.hand[k]-last.hand[k]));
      }
      span=std::max(span,std::abs(pose.ankle[0].z-pose.ankle[1].z));
      last=pose;
    }
    state=next;
  }
  std::printf("%s %.2f m/s   span %.3f m   lift %.3f m   foot %.4f m/frame   wrist %.4f m/frame   landings %d\n",
    female?"female":"male",speed,span,lift,footStep,wristStep,landings);
  // Measured above the rolling heel/toe, not the ankle. A normal walk
  // clears the ground by a few centimetres, a run by much more.
  check(span>.38f&&lift>(blend>.5f?.075f:.02f)&&landings>=3,"lost leg swing");
  check(std::abs(landings-cycles)<=1,"missed or duplicate foot strike");
  check(footStep<.10f&&wristStep<.09f,"discontinuity at 60 Hz");
  auto phase=state.phase;
  for(int i=0;i<12;++i)state.advance(0,.05f,1);
  check(state.phase==phase&&state.amount==0&&state.run==0,"idle feet crept");
}
}
int main(){
  for(bool female:{false,true})
    for(float speed:{1.31f,1.44f,1.56f,3.55f,4.6f})sampleCycle(female,speed);
  Stride a{.97f,1,0,1},b{.03f,1,1,1};
  const auto halfway=a.between(b,.5f);
  check(std::abs(std::remainder(halfway.phase,1.f))<.00001f&&halfway.run==.5f,"backward wrap");
  Stride shortStep,longStep;
  for(int i=0;i<25;++i){
    shortStep.advance(.06f,.05f,.8f);
    longStep.advance(.075f,.05f,1.f);
  }
  check(std::abs(shortStep.phase-longStep.phase)<.00001f,"body size applied twice");
}
