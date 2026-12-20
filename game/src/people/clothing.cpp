#include "clothing.hpp"
namespace battle::people {
using enum Joint;
namespace {
V tint(Style s){
  // Linear reflectance. Leather takes the same dye more darkly in the mesh.
  constexpr V wool[]={{.63f,.514f,.339f},{.394f,.056f,.033f},{.064f,.155f,.261f},
    {.168f,.254f,.122f},{.502f,.249f,.045f},{.218f,.063f,.111f},{.129f,.061f,.032f}};
  return wool[int(s.dye)]*(s.tier==Quality::Fine?1.14f:1.f);
}
}
Wardrobe::Garments::Garments(const Assets& a){
  if(a.has("m-hide")){
    auto layer=[&](const std::string& base){
      return Defence{a.id(base),a.id(base+"-arm"),a.id(base+"-cuff")};
    };
    hide=layer("m-hide");gambeson=layer("m-gambeson");mail=layer("m-mail");
  }
  auto series=[&](auto& out,std::string prefix){
    for(size_t i=0;i<std::size(out);i++)out[i]=a.id(prefix+std::to_string(i));
  };
  series(women.shirt,"f-shirt");series(women.yoke,"f-yoke");
  for(int i=0;i<3;++i)series(coat[i],"m-coat"+std::to_string(i)+"-");
  series(arm,"m-arm");cuff[0]=a.id("m-cuff1");cuff[1]=a.id("m-cuff2");
  workBraces=a.id("f-work-braces");workSkirt=a.id("f-work-apron");workSleeve=a.id("f-work-arm");
  waist=a.id("m-join");bycocket=a.id("bycocket");
  series(sleeve,"arm");series(hose,"trouser");
  series(skirt,"skirt");series(hatband,"hatband");series(bootband,"bootband");
  series(boot,"boot");
  kerchief=a.id("kerchief");stocking=a.id("stocking");turnshoe=a.id("turnshoe");
  bonnet=a.id("bonnet");trousers=a.id("trousers");
  wrap=a.id("wrap");strap=a.id("strap-shoe");binding=a.id("binding");
  puffs=a.id("puffs");breeches=a.id("breeches");pin=a.id("pin");
}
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
  return {closed,head!=Headwear::None||(outfit.has_value()&&coat<Coat::Hide),plate,plate,
          gloves==Gloves::Gauntlets,gloves!=Gloves::None};
}
Wardrobe::Wardrobe(const Assets& library){
  if(library.has("m-coat0-0"))garments.emplace(library);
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
  const bool woman=body==Body::Female;
  const bool labour=clothes.coat==Coat::Apron;
  const bool fitted=clothes.outfit&&clothes.outfit->fits(body);
  // A cuirass covers the torso. Fitted boots and legwear remain visible
  // when the issued kit leaves those slots unarmoured.
  const auto* g=garments&&(fitted||labour||clothes.coat>=Coat::Hide)?&*garments:nullptr;
  const auto* layer=!g||woman||!g->hide.torso?nullptr:
      clothes.coat==Coat::Hide?&g->hide:clothes.coat==Coat::Gambeson?&g->gambeson:
      clothes.coat==Coat::Mail?&g->mail:nullptr;
  const auto style=[&](Slot slot){
    if(fitted)return (*clothes.outfit)[slot];
    constexpr Dye samples[]{Dye::Flax,Dye::Flax,Dye::Woad,Dye::Umber};
    return Style{Quality::Sturdy,Pattern::Solid,samples[int(slot)],uint8_t(slot==Slot::Legs?2:slot==Slot::Boots?1:0),body};
  };
  auto hat=style(Slot::Hat),shirt=style(Slot::Shirt),legs=style(Slot::Legs),boots=style(Slot::Boots);
  if(g&&woman&&labour){
    hat={Quality::Sturdy,Pattern::Solid,Dye::Flax,2,body};
    legs.cut=0;
  }
  if(!clothes.standard)a.hide(Standard);
  if(clothes.cloak!=Cloak::Mantle)a.hide(Mantle);
  if(clothes.cloak==Cloak::Cape)a.mount(f.cape,Torso);
  switch(clothes.head){
    case Headwear::Helm:break;
    case Headwear::Sallet:a.route(Head,Sallet);break;
    case Headwear::Visor:a.route(Head,Visor);break;
    default:
      a.hide(Head);
      if(layer)break;
      if(g){
        Basis crown=a.at(Head)*(hat.cut==0?pitch(-.164f):pitch(0));
        uint32_t model=hat.cut==0?straw:hat.cut==1?(woman?g->bonnet:cap):(woman?g->kerchief:g->bycocket);
        if(woman&&hat.cut==0)crown=scaled(crown,1.072f,1.02f,1.071f);
        a.mount(model,crown,tint(hat));
        if(!(woman&&hat.cut==1))a.mount(g->hatband[int(hat.pattern)],crown,tint(hat));
        if(hat.tier==Quality::Fine)a.mount(g->pin,crown*shift({.065f,.082f,.107f})*yaw(.52f));
        break;
      }
      if(clothes.head==Headwear::Straw)a.mount(straw,a.at(Head)*pitch(-.164f));
      if(clothes.head==Headwear::Cap)a.mount(cap,Head);
      break;
  }
  if(!plate){
    a.hide(Torso);a.hide(Hips);
    if(layer)a.mount(layer->torso,Torso);
    else if(g){
      if(!woman){
        a.mount(g->coat[shirt.cut][int(shirt.pattern)],a.at(Torso),tint(shirt));
      }else{
        a.mount(g->women.shirt[int(shirt.pattern)],a.at(Torso),tint(shirt));
        // The laced leather bodice sits outside the folded linen. Give the
        // back and side seams room when viewed over the wearer's shoulder.
        const int cut=labour?0:shirt.cut;
        auto bodice=a.at(Torso);
        if(cut==2)bodice=scaled(bodice,1.042f,1.008f,1.081f);
        a.mount(g->women.yoke[cut],bodice,tint(shirt));
      }
      if(!labour&&shirt.tier==Quality::Fine)a.mount(g->pin,a.at(Torso)*shift({.071f,.398f,.144f})*yaw(.29f));
    }else a.mount(clothes.shirt==Shirt::Linen?f.tunic:f.doublet,Torso);
    // Let each half of the split apron ride over its own raised knee.
    auto hips=a.at(Hips);
    auto drape=[&](Joint thigh) {
      V up=a.at(thigh).y;
      return std::clamp(std::atan2(-up.dot(hips.z),up.dot(hips.y))-.246f,0.f,.94f);
    };
    float l=drape(LeftThigh),r=drape(RightThigh);
    if(g&&woman){
      float knee=std::max(l,r);
      auto cloth=hips*pitch(-knee*.35f);
      float length=legs.cut==0?.818f:legs.cut==1?.966f:1.094f;
      auto skirt=scaled(cloth,legs.cut==0?.957f:1.f,length,1.f+knee*.47f);
      a.mount(g->skirt[int(legs.pattern)],skirt,tint(legs));
      if(legs.cut==1)a.mount(g->wrap,skirt,tint(shirt));
      if(labour){
        a.mount(g->workBraces,Torso);
        a.mount(g->workSkirt,scaled(cloth,1,1,1+knee*.47f));
      }
    }else if(g)a.mount(g->waist,layer?scaled(hips,.925f,1.f,.855f):hips,tint(legs));
    else a.mount(f.hem,hips*pitch(-std::max(l,r)*.4f));
    if(clothes.belt&&!(g&&woman&&labour))
      a.mount(f.belt,layer?scaled(hips,1.f,1.f,1.042f):g&&!labour?scaled(hips,.929f,1.f,.94f):hips);
    if(labour&&!(g&&woman)){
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
      a.hide(upper);
      if(layer){
        a.mount(layer->arm,upper);
        a.mount(layer->cuff,fore);
      }else if(g){
        if(!woman){
          a.mount(g->arm[shirt.cut],a.at(upper),tint(shirt));
          if(shirt.cut)a.mount(g->cuff[shirt.cut-1],a.at(fore),tint(shirt));
        }else{
        if(labour){a.mount(g->workSleeve,a.at(upper),tint(shirt));}
        else{
        float radius=.913f;
        auto arm=scaled(a.at(upper),radius,1,radius);
        a.mount(g->sleeve[int(shirt.pattern)],arm,tint(shirt));
        if(woman&&shirt.cut==1)a.mount(g->puffs,arm,tint(shirt));
        if(shirt.tier!=Quality::Plain)a.mount(g->binding,scaled(arm,1.514f,1.96f,1.24f));
        }
        }
      }else a.mount(f.sleeve,upper);
    }
    if(a.grasped[i])a.hide(fore);
    else if(clothes.gloves!=Gloves::Gauntlets){
      a.hide(fore);
      if(clothes.gloves==Gloves::Leather)a.mount(glove[i][a.relaxed[i]],fore);
    }
    if(g){
      if(!clothes.cuisses){
        a.hide(thigh);
        a.mount(g->hose[int(legs.pattern)],a.at(thigh),tint(legs));
        if(!woman&&legs.cut)a.mount(legs.cut==1?g->breeches:g->trousers,a.at(thigh),tint(legs));
      }
      if(!clothes.greaves){
        a.hide(shin);
        a.mount(g->stocking,a.at(shin),tint(legs));
        auto shaft=woman?scaled(a.at(shin),.965f,1.f,.981f):a.at(shin);
        a.mount(g->boot[boots.cut],shaft,tint(boots));
        a.mount(g->bootband[int(boots.pattern)],a.at(shin),tint(boots));
      }
      if(!clothes.sabatons){
        a.hide(foot);
        auto last=woman?scaled(a.at(foot),.94f,1.f,.938f):a.at(foot);
        a.mount(g->turnshoe,last,tint(boots));
        if(woman||boots.tier==Quality::Fine)a.mount(g->strap,last);
      }
      continue;
    }
    if(!clothes.cuisses){a.hide(thigh);a.mount(f.hose,thigh);}
    if(!clothes.greaves){a.hide(shin);a.mount(gaiter,shin);}
    if(!clothes.sabatons){a.hide(foot);a.mount(shoe,foot);}
  }
}
} // namespace battle::people
