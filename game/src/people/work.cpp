#include "work.hpp"
namespace battle::people {
// The load, turn, press and recovery curves are adapted from the original
// RPG character work.js. The same two-bone solver handles combat and work.
WorkPose workPose(Grip grip,float phase,float bounce,float stride,float run,float distance){
  WorkPose p;
  p.hands[0]={.279f,.822f+bounce,.122f-.234f*stride};
  p.hands[1]={-.279f,.822f+bounce,.122f+.234f*stride};
  p.pelvis=-.157f*stride;
  p.twist=.19f*stride;
  p.lean=.071f+.15f*run;
  auto pulse=[&](float a,float b,float c,float d){
    return ease((phase-a)/(b-a))-ease((phase-c)/(d-c));
  };
  if(grip==Grip::Relaxed)return p;
  if(grip==Grip::Carry){
    p.lean+=.107f;
    p.hands[0]={.243f,.963f+bounce,.367f};
    p.hands[1]={-.243f,.963f+bounce,.367f};
    return p;
  }
  if(grip==Grip::Pluck){
    const float reach=pulse(.067f,.46f,.539f,.86f);
    const float lean=pulse(0,.386f,.528f,.933f);
    const float pull=ease((phase-.527f)/.242f);
    p.drop=.247f*lean;
    p.shift=-.07f*lean;
    p.lean+=(.52f-.08f*pull)*lean;
    p.pelvis=.34f*lean;
    p.twist=reach*.38f-.19f*pull*lean;
    V goal={-.08f-.237f*pull,.663f+.34f*pull,.793f-.524f*pull};
    p.hands[1]=p.hands[1]+(goal-p.hands[1])*pulse(.04f,.384f,.762f,.997f);
    p.hands[0]=p.hands[0]+V{.046f,.043f,.344f}*reach;
    return p;
  }
  bool low=grip==Grip::Mine, hammer=grip==Grip::Hammer;
  float load=pulse(0,.22f,.231f,.51f),turn=pulse(.25f,.549f,.64f,.94f);
  float press=pulse(.3f,.609f,.679f,.97f),lift=pulse(.019f,.287f,.295f,.56f);
  float swing=ease((phase-.27f)/.31f);
  float drive=swing*swing-ease((phase-.61f)/.355f);
  float arc=std::sin(pi*swing),recoil=pulse(.607f,.681f,.684f,.92f);
  p.pelvis+=(low?.344f:.442f)*(turn-load);
  p.twist+=(low?.356f:.544f)*(press-lift);
  p.shift=(low?-.064f:0)-.055f*load+.067f*press;
  p.drop=(low?.185f:.108f)*press-.022f*load;
  p.lean+=(low?.559f:.231f)*press-.112f*load;
  p.bank=.069f*lift-.082f*press;
  p.hands[1]={-.323f+.247f*drive-.027f*lift,.963f+bounce+.543f*lift+
    (hammer?.081f:low?-.246f:-.095f)*drive+.05f*recoil,
    .229f+.119f*stride+(hammer?.468f:.352f)*drive+.242f*arc-.147f*lift};
  // Reach the near face of the trunk with the bit, keeping the poll behind it.
  if(grip==Grip::Chop){
    float extension=std::clamp(distance-1.25f,-.105f,.14f);
    p.hands[1].z+=(.056f+extension)*drive;
    p.lean+=.085f*drive;
  }
  p.tilt=.568f-1.44f*lift+(low?1.42f:hammer?1.053f:.665f)*drive-.093f*recoil;
  p.sweep=.115f-.55f*lift;
  if(!hammer){
    V guide=p.hands[1]+(yaw(p.sweep)*pitch(p.tilt)).y*(-.132f-.016f*load);
    p.hands[0]=p.hands[0]+(guide-p.hands[0])*pulse(0,.192f,.739f,.99f);
  }else p.hands[0]=p.hands[0]+V{-.073f,.142f,.284f}*turn;
  return p;
}
} // namespace battle::people
