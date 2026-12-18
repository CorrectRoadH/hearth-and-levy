#include "clothing.hpp"
namespace battle::people {
using enum Joint;
Clothing Clothing::harness(int id){
  Clothing c;
  float style=random(id+195);
  c.head=style<.46f?Headwear::Helm:style<.79f?Headwear::Sallet:Headwear::Visor;
  c.coat=Coat::Plate;
  c.gloves=Gloves::Gauntlets;
  c.cuisses=c.greaves=c.sabatons=true;
  c.standard=id%47==7;
  if(random(id+418)<.37f||c.standard)c.cloak=Cloak::Mantle;
  return c;
}
Coverage Clothing::coverage()const{
  bool closed=head==Headwear::Helm||head==Headwear::Visor||head==Headwear::Sallet;
  bool plate=coat==Coat::Plate;
  return {closed,head!=Headwear::None,plate,plate,gloves==Gloves::Gauntlets,gloves!=Gloves::None};
}
Wardrobe::Wardrobe(const Assets& library){
  for(int i:{0,1}){
    auto fitted=[&](const char* part){return library.id(std::string(i?"f-":"m-")+part);};
    fit[i]={fitted("tunic"),fitted("doublet"),fitted("belt"),fitted("cape"),fitted("bib"),
      fitted("apron-l"),fitted("apron-r"),fitted("hem"),fitted("sleeve"),fitted("hose")};
    glove[i][0]=library.id(i?"glove-r":"glove-l");
    glove[i][1]=library.id(i?"mitten-r":"mitten-l");
  }
  straw=library.id("straw");cap=library.id("cap");
  gaiter=library.id("gaiter");shoe=library.id("shoe");
}
void Wardrobe::dress(const Attachments& a,Body body,const Clothing& clothes)const{
  const Fit& f=fit[unsigned(body)];
  const bool plate=clothes.coat==Coat::Plate;
  if(!clothes.standard)a.hide(Standard);
  if(clothes.cloak!=Cloak::Mantle)a.hide(Mantle);
  if(clothes.cloak==Cloak::Cape)a.mount(f.cape,Torso);
  switch(clothes.head){
    case Headwear::Helm:break;
    case Headwear::Sallet:a.route(Head,Sallet);break;
    case Headwear::Visor:a.route(Head,Visor);break;
    default:
      a.hide(Head);
      if(clothes.head==Headwear::Straw)a.mount(straw,a.at(Head)*pitch(-.164f));
      if(clothes.head==Headwear::Cap)a.mount(cap,Head);
      break;
  }
  if(!plate){
    a.hide(Torso);a.hide(Hips);
    a.mount(clothes.shirt==Shirt::Linen?f.tunic:f.doublet,Torso);
    // Let each half of the split apron ride over its own raised knee.
    auto hips=a.at(Hips);
    auto drape=[&](Joint thigh) {
      V up=a.at(thigh).y;
      return std::clamp(std::atan2(-up.dot(hips.z),up.dot(hips.y))-.246f,0.f,.94f);
    };
    float l=drape(LeftThigh),r=drape(RightThigh);
    a.mount(f.hem,hips*pitch(-std::max(l,r)*.4f));
    if(clothes.belt)a.mount(f.belt,Hips);
    if(clothes.coat==Coat::Apron){
      a.mount(f.bib,Torso);
      auto panel=[&](uint32_t model,float angle){
        a.mount(model,hips*shift({0,.07f,.174f})*pitch(-angle*.89f)*shift({0,-.07f,-.174f}));
      };
      panel(f.apronLeft,l);panel(f.apronRight,r);
    }
  }
  for(unsigned i=0;i<2;i++){
    Joint upper=i?RightArm:LeftArm,fore=i?RightForearm:LeftForearm;
    Joint thigh=i?RightThigh:LeftThigh,shin=i?RightShin:LeftShin,foot=i?RightFoot:LeftFoot;
    if(!plate){
      a.hide(upper);a.mount(f.sleeve,upper);
    }
    if(clothes.gloves!=Gloves::Gauntlets){
      a.hide(fore);
      if(clothes.gloves==Gloves::Leather)a.mount(glove[i][a.relaxed[i]],fore);
    }
    if(!clothes.cuisses){a.hide(thigh);a.mount(f.hose,thigh);}
    if(!clothes.greaves){a.hide(shin);a.mount(gaiter,shin);}
    if(!clothes.sabatons){a.hide(foot);a.mount(shoe,foot);}
  }
}
} // namespace battle::people
