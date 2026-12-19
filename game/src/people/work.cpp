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
  if(grip==Grip::Sow){
    // Support the seed pouch with the left hand. Reach into it, raise
    // a handful, scatter in a wide arc, and recover with a relaxed wrist.
    float scoop=pulse(.006f,.21f,.245f,.465f);
    float cast=pulse(.318f,.612f,.642f,.989f);
    float lift=wave(phase,.203f,.394f,.621f);
    float back=wave(phase,.595f,.789f,.975f);
    p.lean=.111f+.106f*scoop+.068f*cast;
    p.drop=.044f*scoop+.021f*back;
    p.pelvis=.174f*scoop-.215f*cast;
    p.twist=.467f*scoop-.409f*cast;
    p.bank=-.077f*scoop+.072f*back;
    p.hands[0]={.356f,1.028f-.06f*scoop,.343f+.03f*cast};
    p.hands[1]={-.219f+.411f*scoop-.178f*cast-.173f*back,
                .868f+.131f*scoop+.279f*lift+.27f*cast-.077f*back,
                .284f+.097f*scoop+.176f*lift+.361f*cast};
    p.tilt=1.123f+.478f*scoop-.151f*cast;
    p.edge=-.33f-.82f*back;
    return p;
  }
  if(grip==Grip::Reap){
    float grasp=pulse(.018f,.25f,.713f,.964f);
    float reach=pulse(.103f,.377f,.522f,.909f);
    float draw=pulse(.36f,.567f,.637f,.894f);
    float bundle=wave(phase,.55f,.732f,.976f);
    p.lean=.335f+.476f*grasp-.193f*bundle;
    p.drop=.098f+.179f*grasp;
    p.shift=-.024f-.059f*reach;
    p.pelvis=.22f*reach-.303f*draw;
    p.twist=.381f*reach-.564f*draw;
    p.bank=.043f+.061f*reach-.138f*bundle;
    p.hands[0]={.263f-.17f*grasp,.783f-.14f*grasp+.195f*bundle,.36f+.334f*grasp-.169f*bundle};
    p.hands[1]={-.346f+.201f*reach-.217f*draw,.719f-.288f*reach+.074f*bundle,.336f+.437f*reach-.226f*draw};
    p.tilt=.771f+1.165f*reach+.39f*draw;
    p.sweep=-.183f+.451f*reach-.745f*draw;
    // The sickle curves along local +X. Keep the hook across the stalks, beneath the left wrist.
    p.edge=-.264f+.331f*reach-.233f*draw;
    return p;
  }
  if(grip==Grip::Shear){
    // Keep a steadying palm on the near flank, advancing the sprung
    // blades along the fleece twice per pass. Recover with a lifted wrist.
    const float press=.5f-.5f*std::cos(4*pi*phase);
    const float advance=pulse(.03f,.74f,.80f,1.f);
    const float reset=pulse(.724f,.812f,.914f,1.f);
    p.drop=.178f+.021f*press-.033f*reset;
    p.lean=.662f+.084f*advance-.101f*reset;
    p.shift=-.013f;
    p.pelvis=.094f+.113f*advance;
    p.twist=.111f+.232f*advance;
    p.bank=.072f-.113f*advance;
    p.hands[0]={.222f,.682f+.013f*press,.617f};
    p.hands[1]={-.263f+.281f*advance,.718f-.051f*press+.075f*reset,
                .456f+.065f*press-.056f*reset};
    p.tilt=1.562f+.168f*press-.236f*reset;
    p.sweep=.542f-.362f*advance;
    p.edge=-.153f;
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
