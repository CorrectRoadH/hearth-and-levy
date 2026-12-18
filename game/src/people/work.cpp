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
  if(grip>=Grip::Carry){
    // Bring dense loads closer to the apron. Timber rests across the
    // forearms, baskets are held at the rim with a short, level gait.
    bool logs=grip==Grip::Timber;
    float load=grip==Grip::Ore?1.f:grip==Grip::Stone?.82f:logs?.61f:.21f;
    float reach=logs?.398f:.392f-.052f*load;
    float height=(logs?.913f:1.023f-.102f*load)+bounce*(1-.42f*load);
    float span=logs?.222f:.219f;
    p.lean+=.112f*load;
    p.shift=-.045f*load;
    p.twist*=.43f;
    p.drop=.025f*load;
    p.bank=.011f*stride;
    p.hands[0]={span,height,reach};p.hands[1]={-span,height,reach};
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
  if(grip==Grip::Hammer){
    // Short, elbow-led blows. The free hand steadies the work outside the
    // striking line, without ever joining the hand on the short haft.
    float cock=pulse(0,.314f,.335f,.568f);
    float drive=pulse(.324f,.579f,.61f,.965f);
    float rebound=wave(phase,.579f,.672f,.804f);
    float brace=pulse(.013f,.28f,.728f,.982f);
    p.pelvis+=.133f*(drive-cock);
    p.twist+=.242f*drive-.218f*cock;
    p.lean+=.176f*drive;
    p.shift=.044f*drive;p.drop=.071f*drive;
    p.hands[1]={-.287f+.153f*drive,1.003f+.434f*cock+.111f*rebound,
                .267f+.381f*drive+.063f*cock};
    p.hands[0]=p.hands[0]+V{.071f,.136f,.352f}*brace;
    p.tilt=.69f-.934f*cock+.932f*drive-.28f*rebound;
    p.sweep=.086f-.149f*cock;
    return p;
  }
  bool low=grip==Grip::Mine;
  float load=pulse(0,.22f,.231f,.51f),turn=pulse(.25f,.549f,.64f,.94f);
  float press=pulse(.3f,.609f,.679f,.97f),lift=pulse(.019f,.287f,.295f,.56f);
  if(low){
    lift=pulse(.016f,.328f,.342f,.569f);
    press=pulse(.253f,.567f,.722f,.982f);
    turn=pulse(.298f,.561f,.701f,.957f);
  }
  float swing=ease((phase-(low?.318f:.27f))/(low?.262f:.31f));
  float drive=swing*swing-ease((phase-.61f)/.355f);
  float arc=std::sin(pi*swing),recoil=pulse(.607f,.681f,.684f,.92f);
  p.pelvis+=(low?.344f:.442f)*(turn-load);
  p.twist+=(low?.356f:.544f)*(press-lift);
  p.shift=(low?-.064f:0)-.055f*load+.067f*press;
  p.drop=(low?.185f:.108f)*press-.022f*load;
  p.lean+=(low?.559f:.231f)*press-.112f*load;
  p.bank=.069f*lift-.082f*press;
  p.hands[1]={-.268f+.192f*drive+.073f*lift,.963f+bounce+(low?.657f:.531f)*lift+
    (low?-.312f:-.095f)*drive+.05f*recoil,
    .276f+.119f*stride+.306f*drive+.242f*arc-.048f*lift};
  // Reach the near face of the trunk with the bit, keeping the poll behind it.
  if(grip==Grip::Chop){
    float extension=std::clamp(distance-1.25f,-.105f,.14f);
    p.hands[1].z+=(.056f+extension)*drive;
    p.lean+=.085f*drive;
  }
  p.tilt=.568f-(low?1.124f:1.44f)*lift+(low?1.512f:.665f)*drive-.093f*recoil;
  p.sweep=.115f-.55f*lift;
  V guide=p.hands[1]+(yaw(p.sweep)*pitch(p.tilt)).y*(-.129f-.013f*load);
  p.hands[0]=p.hands[0]+(guide-p.hands[0])*pulse(0,.171f,.774f,.99f);
  return p;
}
} // namespace battle::people
