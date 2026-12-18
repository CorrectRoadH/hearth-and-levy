#include "motion.hpp"
namespace battle {
// A stance foot stays at its world position. Only a swinging foot acquires a new
// landing point, including the distance the pelvis will travel before touchdown.
void stepFeet(Motion& u,bool reset,bool working){
  const Point forward{std::sin(u.facing),std::cos(u.facing)}, across{forward.z,-forward.x};
  const float run = ease((std::sqrt(u.velocity.sq())-.55f)/2.5f);
  const float lunge=working||u.planted?0.f:wave(u.phase,.05f,.40f,.83f);
  u.stepClock-=step;
  const int first=u.lead;
  for(int pass=0;pass<2;pass++){
    int k=(first+pass)%2;
    Foot& f=u.feet[k];
    float s=k?-1.f:1.f;
    float lateral=working?.121f-.031f*run:.161f-.063f*run;
    if(working&&u.stature<.98f)lateral*=.89f;
    lateral+=.028f*u.burden;
    float stagger=working?s*.059f+(!k?.119f*lunge:0):s*.177f+(!k?.217f*lunge:0);
    Point stance=u.p+(across*(s*lateral)+forward*(stagger*(1-run)))*u.scale();
    float angle=wrap(u.facing+s*(working?(k?.18f:.117f):(k?.49f:.10f))*(1-run));
    if(reset || (f.at-u.p).sq()>1.69f){
      f={};
      f.at=f.previous=stance;
      f.turn=f.lastTurn=angle;
      continue;
    }
    f.previous=f.at;
    f.lastLift=f.lift;
    f.lastTurn=f.turn;
    float threshold=(.135f+.072f*run)*(1-.22f*u.burden);
    if(f.progress>=1 && u.stepClock<=0 &&
       ((f.at-stance).sq()>threshold*threshold || std::abs(wrap(angle-f.turn))>.48f)){
      f.start=f.at;
      f.duration=(.19f-.02f*run+.022f*u.seed)*(1-.093f*u.burden);
      f.end=stance+u.velocity*(f.duration+.069f);
      f.fromTurn=f.turn;
      f.toTurn=angle;
      f.progress=0;
      u.stepClock=f.duration-.033f*run;
      u.lead=1-k;
    }
    if(f.progress<1){
      f.progress=std::min(1.f,f.progress+step/f.duration);
      float a=ease(f.progress);
      // Re-plan a braking or turning step before its last third.
      if(f.progress<.65f){
        Point aim=stance+u.velocity*((1-f.progress)*f.duration+.069f);
        f.end=f.end+(aim-f.end)*.35f;
      }
      f.at=f.start+(f.end-f.start)*a;
      f.turn=wrap(f.fromTurn+wrap(f.toTurn-f.fromTurn)*a);
      f.lift=(.061f+.157f*run)*(1-.34f*u.burden)*wave(f.progress,0,.41f+.063f*u.burden,1);
    }
  }
}

} // namespace battle
