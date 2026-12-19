#include "improvised.hpp"

namespace battle::people {
namespace {
// The world and eye rigs share contact timing, with separate palm targets
// to accommodate the camera near plane. Angles are unwrapped radians.
struct Key {
  V palm;
  float tilt=0,sweep=0;
  Key operator+(Key b)const{return {palm+b.palm,tilt+b.tilt,sweep+b.sweep};}
  Key operator*(float t)const{return {palm*t,tilt*t,sweep*t};}
};
Key blend(Key a,Key b,float t){return a*(1-t)+b*t;}
V mix(V a,V b,float t){return a+(b-a)*t;}

Key stroke(float phase,Key rest,Key load,Key drive,Key hit,Key follow,bool checked){
  constexpr std::array at{0.f,.308f,.447f,contact,.729f,1.f};
  if(phase<=0||phase>=1)return rest;
  if(checked)follow=blend(hit,load,.41f);
  const Key path[]{rest,load,drive,hit,follow,rest};
  // Plant the load and the end of the follow-through. Through the
  // drive and the instant of contact keep the tangent continuous.
  auto velocity=[&](int i){
    if(i!=2&&i!=3)return Key{};
    const float stop=checked&&i==3?.12f:1.f;
    return (path[i+1]+path[i-1]*-1.f)*(stop/(at[i+1]-at[i-1]));
  };
  int i=0;
  while(phase>at[i+1])++i;
  const float dt=at[i+1]-at[i], t=(phase-at[i])/dt;
  return blend(path[i],path[i+1],ease(t))+
         velocity(i)*(dt*t*(1-t)*(1-t))+velocity(i+1)*(dt*t*t*(t-1));
}

void fists(ImprovisedPose& p,const Motion& m,float phase,bool eye,float wind,float drive,float guard){
  const float weight=m.strike==Strike::overhead?1.f:m.highGuard;
  const bool left=m.strike==Strike::left;
  const float turn=left?std::lerp(-1.f,1.f,weight):1.f;
  const float follow=wave(phase,.513f,.697f,.985f)*(m.checked?.12f:1.f);
  p.hips={turn*(.044f*drive-.039f*wind),-.039f*wind-.054f*drive,.121f*drive-.032f*wind};
  p.pelvis=-.12f+turn*(.367f*wave(phase,.243f,.51f,.863f)-.174f*wind);
  p.twist=-.16f+turn*((left?.62f:.84f)*drive-.324f*wind+.147f*follow);
  p.lean=.124f+.144f*drive-.052f*wind+.068f*guard;
  p.bank=turn*(.113f*wind-.097f*drive-.081f*weight*follow);
  for(int k:{0,1}){
    const float s=k?-1.f:1.f;
    const auto select=[&](V world,V near){return eye?near:world;};
    const V rest=p.palm[k];
    const V raised=select({s*.132f,1.467f,.332f},{s*.143f,-.061f,.367f});
    const V cover=mix(rest,raised,.74f*drive+.23f*wind);
    // A short lead jab, rear straight and looping overhand have different
    // arcs. The unused hand protects the cheek through the extension.
    auto straight=stroke(phase,{rest},
      {select({s*(k?.253f:.187f),1.375f,k?.166f:.303f},{s*.207f,-.113f,k?.298f:.36f})},
      {select({s*(k?.208f:.159f),1.394f,.452f},{s*.155f,-.094f,.449f})},
      {select({s*.033f,m.strike==Strike::thrust?1.234f:1.436f,.893f},{s*.018f,-.064f,.603f})},
      {select({-s*.017f,1.36f,.643f},{s*.044f,-.108f,.486f})},m.checked);
    auto power=stroke(phase,{rest},
      {select({-.334f,1.51f,.092f},{-.279f,-.051f,.282f})},
      {select({-.299f,1.654f,.387f},{-.192f,.027f,.417f})},
      {select({-.032f,1.401f,.892f},{-.024f,-.072f,.598f})},
      {select({.147f,1.185f,.543f},{.081f,-.168f,.461f})},m.checked);
    const bool active=left?!k:k;
    p.palm[k]=mix(mix(active?straight.palm:cover,k?power.palm:cover,weight),raised,guard);
    const float extend=drive*std::lerp(float(active),float(k),weight);
    p.roll[k]=s*(.34f+.888f*extend-.173f*guard);
    p.pole[k]={s*(.74f+.514f*extend),-.92f+.655f*weight*extend,-.49f};
  }
}
void cudgel(ImprovisedPose& p,const Motion& m,float phase,bool eye,float wind,float drive,float guard){
  const bool left=m.strike==Strike::left;
  const float high=m.strike==Strike::overhead?1.f:m.highGuard;
  const float turn=left?std::lerp(-1.f,1.f,high):1.f;
  const float follow=wave(phase,.48f,.714f,.995f)*(m.checked?.19f:1.f);
  const auto key=[&](V world,V near,float tilt,float sweep){return Key{eye?near:world,tilt,sweep};};
  const Key rest=key({-.305f,1.104f,.381f},{-.221f,-.17f,.413f},.453f,.149f);
  const Key hit=key({-.106f,1.289f,.664f},{-.083f,-.117f,.533f},1.651f,left?-.117f:.148f);
  const Key cut=left?
      stroke(phase,rest,
        key({.116f,1.282f,.326f},{.064f,-.114f,.357f},.747f,1.251f),
        key({.066f,1.348f,.493f},{.04f,-.091f,.464f},1.246f,.802f),
        hit,key({-.528f,1.061f,.323f},{-.319f,-.221f,.376f},1.989f,-1.177f),m.checked):
      stroke(phase,rest,
        key({-.504f,1.471f,.027f},{-.294f,-.052f,.279f},.614f,-1.749f),
        key({-.438f,1.43f,.396f},{-.234f,-.078f,.427f},1.229f,-.931f),
        hit,key({.243f,1.087f,.423f},{.165f,-.213f,.434f},1.893f,1.418f),m.checked);
  const auto over=stroke(phase,rest,
      key({-.269f,1.778f,.008f},{-.237f,.079f,.346f},eye?-.338f:-.863f,.232f),
      key({-.232f,1.814f,.388f},{-.175f,.046f,.453f},.254f,.192f),
      key({-.086f,1.293f,.666f},{-.088f,-.108f,.532f},1.529f,.137f),
      key({-.071f,.989f,.531f},{-.079f,-.265f,.484f},2.316f,.122f),m.checked);
  auto swing=blend(cut,over,high);
  swing=blend(swing,key({-.293f,1.347f,.42f},{-.211f,-.091f,.414f},.816f,1.156f),guard);
  p.hips={turn*(.061f*drive-.03f*wind),-.041f*wind-.069f*drive,.109f*drive-.068f*wind};
  p.pelvis=-.093f+turn*(.338f*wave(phase,.236f,.505f,.871f)-.213f*wind);
  p.twist=-.162f+turn*(-.459f*wind+.608f*drive+.409f*follow);
  p.lean=.092f-.137f*wind+.178f*drive+.129f*high*follow;
  p.bank=-turn*(.124f*drive+.092f*follow-.106f*wind);
  p.tilt=swing.tilt;
  p.sweep=swing.sweep;
  p.palm[1]=swing.palm;
  p.palm[0]=eye?V{.272f,-.232f,.378f}:V{.273f,1.183f,.357f};
  p.palm[0]=p.palm[0]+V{.115f*(left?wind:follow),-.12f*follow+.122f*guard,-.156f*follow-.089f*drive};
  p.pole[1]={-1.18f,-.824f+.614f*wind,-.38f};
}
void hurl(ImprovisedPose& p,const Motion& m,float phase,bool eye,float wind,float drive,float guard){
  auto key=[&](V world,V near){return Key{eye?near:world};};
  const auto hand=stroke(phase,{p.palm[1]},
       key({-.451f,1.604f,-.261f},{-.266f,.003f,.308f}),
       key({-.309f,1.851f,.023f},{-.218f,.112f,.347f}),
       key({-.099f,1.681f,.422f},{-.071f,.046f,.471f}),
       key({.179f,1.069f,.493f},{.138f,-.242f,.463f}),false);
  const float follow=wave(phase,.481f,.703f,.993f);
  const float point=wave(phase,0,.307f,.589f);
  p.palm[0]=mix(p.palm[0],eye?V{.114f,-.076f,.501f}:V{.147f,1.428f,.81f},point);
  p.palm[0]=p.palm[0]+V{.134f,-.229f,-.234f}*follow;
  p.palm[1]=hand.palm;
  if(!eye){
    const V pivot{0,1.49f,0};
    p.palm[1]=pivot+pitch(-m.aimPitch*wave(phase,.357f,contact,.784f)).dir(p.palm[1]-pivot);
  }
  p.pole[1]={-1.049f,-.818f+.945f*wind+.103f*drive,-.635f-.427f*wind};
  p.roll[1]=-.162f+.462f*wind-1.02f*follow;
  p.hips={.063f*drive-.052f*wind,-.035f*wind-.056f*drive,.114f*drive-.074f*wind};
  p.pelvis=-.133f-.246f*wind+.483f*wave(phase,.199f,.5f,.901f);
  p.twist=-.209f-.714f*wind+.854f*drive+.371f*follow;
  p.lean=.094f-.173f*wind+.184f*drive+.165f*follow+.058f*guard;
  p.bank=.156f*wind-.128f*follow;
}
} // namespace

ImprovisedPose improvisedPose(const Motion& m,Grip grip,float phase,float guard,float dash,
                              float bounce,float stride,bool eye){
  const float wind=wave(phase,0,.277f,.516f);
  const float drive=wave(phase,.297f,.587f,.956f);
  ImprovisedPose p;
  p.palm[0]=eye?V{.194f,-.134f,.402f}:V{.17f,1.344f,.391f};
  p.palm[1]=eye?V{-.208f,-.153f,.374f}:V{-.196f,1.289f,.305f};
  p.pole[0]={.841f,-.915f,-.495f};p.pole[1]={-.841f,-.915f,-.495f};
  if(grip==Grip::Fists)fists(p,m,phase,eye,wind,drive,guard);
  else if(grip==Grip::Stick)cudgel(p,m,phase,eye,wind,drive,guard);
  else hurl(p,m,phase,eye,wind,drive,guard);
  const float gait=1-ease((wind+drive+guard)*1.6f);
  for(int i:{0,1}){
    const float s=i?-1.f:1.f;
    p.palm[i]=p.palm[i]+V{.03f*s*dash*gait,bounce+gait*(s*.026f*stride-.134f*dash),
                            gait*(.047f*s*stride-.052f*dash)};
  }
  return p;
}
} // namespace battle::people
