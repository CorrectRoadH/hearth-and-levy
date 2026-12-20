#include "fitting.hpp"
#include "ui/i18n.hpp"
#include <array>
#include <string_view>
namespace battle::rts {
using namespace people;
using namespace ink;

namespace {
constexpr std::array names{"Base","Worker","Trader","Guard","Knight","Spear","Archer","Miner","Builder","Rome"};
constexpr std::array clothNames{"Homespun","Madder","Market","Woad","Traveller","Orchard","Miller","Garnet","Autumn","Sunday"};
using Layer=people::Slot;
}
namespace {
template<class T> void stepChoice(T& item,int d,int count){
  item=T((int(item)+d+count)%count);
}
}

void Fitting::select(int index) {
  outfit=index;
  if(index>=0){
    current=tailoring?tailoringSample(index,Body::Male):preset(index);
    if(tailoring)femaleSample=tailoringSample(index,Body::Female);
  }
  zoom=0;
}
void Fitting::activate(Control control,int d){
  auto& c=current.clothes;
  auto& gear=current.gear;
  if(tailoring&&c.outfit){
    if(control==Control::Section){garment=d;return;}
    if(control==Control::Activity){stepChoice(activity,d,8);moving=true;return;}
    for(int i:{0,1})if(row<0||row==i){
      auto& item=i?femaleSample.clothes:c;
      Style& s=(*item.outfit)[Layer(garment)];
      switch(control){
        case Control::Cut:stepChoice(s.cut,d,cutCount);break;
        case Control::Weave:stepChoice(s.pattern,d,int(Pattern::Count));break;
        case Control::Colour:stepChoice(s.dye,d,int(Dye::Count));break;
        case Control::Tier:stepChoice(s.tier,d,int(Quality::Count));break;
        case Control::Apron:item.coat=item.coat==Coat::Apron?Coat::None:Coat::Apron;break;
        case Control::Belt:item.belt=!item.belt;break;
        default:break;
      }
    }
    if(control==Control::Belt)return;
  }
  switch(control){
    case Control::Mode:tailoring=!tailoring;select(tailoring?2:1);break;
    case Control::Preset:select(d);break;
    case Control::Reset:select(outfit);break;
    case Control::Turn:heading+=d*pi*.25f;break;
    case Control::Hide:hud=!hud;break;
    case Control::Move:moving=!moving;break;
    case Control::Row:row=d;zoom=0;break;
    case Control::Hat:stepChoice(c.head,d,6);break;
    case Control::Shirt:stepChoice(c.shirt,d,2);break;
    case Control::Coat:stepChoice(c.coat,d,3);break;
    case Control::Gloves:stepChoice(c.gloves,d,3);break;
    case Control::Cloak:stepChoice(c.cloak,d,3);break;
    case Control::Belt:c.belt=!c.belt;break;
    case Control::Legs:c.cuisses=c.greaves=!c.cuisses;break;
    case Control::Boots:c.sabatons=!c.sabatons;break;
    case Control::Hair:case Control::Beard:
      for(int n:{0,1})if(row<0||row==n){
        if(control==Control::Hair)stepChoice(models[n].hair,d,2);
        else if(n==0)stepChoice(models[n].beard,d,3);
      }
      break;
    case Control::Weapon:
      stepChoice(gear.weapon,d,7);
      if(gear.weapon==Weapon::Bow)gear.shield=Shield::None;
      current.action=gear.weapon==Weapon::Axe?Action::Fell:gear.weapon==Weapon::Pick?Action::Mine:
        gear.weapon==Weapon::Hammer?Action::Build:Action::Ready;
      break;
    case Control::Shield:stepChoice(gear.shield,d,5);break;
    default:break;
  }
}
void Fitting::input(const Input& ev) {
  auto key=ev.value;
  if(ev.event==InputEvent::Wheel){
    float height=zoom?zoom:outfit>=0?2.73f:row<0?5.f:4.36f;
    zoom=std::clamp(height*(key>0?.86f:1.163f),.66f,12.f);
  }
  if(ev.event==InputEvent::MouseMove||ev.event==InputEvent::LeftDown||ev.event==InputEvent::RightDown){
    mouse=canvas.ui(ev.at);
    if(hud&&ev.event!=InputEvent::MouseMove)for(auto b:buttons)if(b.rect.has(mouse)){
      activate(b.control,b.value);return;
    }
  }
  if(ev.event!=InputEvent::KeyDown)return;
  if(key==KeyEscape)open=false;
  if(key==KeyTab)hud=!hud;
  if(key==KeySpace)moving=!moving;
  if(key==KeyLeft||key==KeyRight)activate(Control::Turn,key==KeyLeft?-1:1);
  if(key=='M'||key=='F'||key=='B')activate(Control::Row,key=='B'?-1:key=='F');
  if((key>='0'&&key<='9')||key=='A')select(key=='A'?-1:int(key-'0'));
  if(key=='R')activate(Control::Reset,0);
}
void Fitting::camera(Screen& s)const{
  float view=zoom?zoom:outfit>=0?(hud?2.76f:2.21f):row<0?(hud?5.f:4.1f):(hud?4.33f:3.76f);
  s.cam.view_height=view;
  float x=hud&&outfit>=0?-.188f*view:0;
  float a=s.cam.heading*pi*.25f;
  s.cam.target[0]=x*std::cos(a); s.cam.target[2]=-x*std::sin(a);
  s.cam.target[1]=heightAt(0,0)+.86-(hud?.023f*view:0.f);
}
iso_overlay Fitting::draw(const Screen& screen){
  auto& g=canvas;
  g.begin(screen);
  buttons.clear();
  auto button=[&](Box r,std::string_view label,Control ctl,int value,bool chosen=false){
    bool hover=r.has(mouse);
    g.rect(r,chosen?gold:hover?0x43555b:0x1b292f,.98f);
    g.fade(r,chosen?0xd2974f:0x425256,.27f,true);
    g.border(r,chosen||hover?gold:0x615641,.85f);
    g.text(r.centre().x,r.centre().z,i18n::tr(label),chosen?dark:cream,Font::Bold,Aln::Middle);
    buttons.push_back({r,ctl,value});
  };
  g.fade({0,0,g.width,160},0x040809,.71f,true);
  g.fade({0,g.height-150,g.width,150},0x040809,.75f,true,true);
  g.panel({24,24,342,73});
  g.mark(Mark::Helmet,{65,59},49,gold);
  g.label(108,45,"CHARACTERS");
  g.text(107,73,i18n::tr(tailoring?"Tailoring":"Wardrobe"),cream,Font::Heading);
  button({238,42,111,37},tailoring?"Wardrobe":"Tailoring",Control::Mode,0);
  float x=g.width*.5f-146;
  for(int i=0;i<3;i++)button({x+98*i,38,94,44},std::array{"Both","Male","Female"}[i],Control::Row,i-1,row==i-1);
  x=g.width-341;
  button({x,38,58,44},"<",Control::Turn,-1);
  button({x+62,38,182,44},moving?"Return to idle":"Play action",Control::Move,0,moving);
  button({x+248,38,58,44},">",Control::Turn,1);
  if(outfit>=0){
    float y=g.height*.5f-327;
    g.panel({24,y,342,631});
    g.mark(Mark::Diamond,{54,y+35},10,gold);
    g.text(72,y+35,i18n::tr(tailoring?clothNames[outfit]:names[outfit]),cream,Font::Heading);
    button({253,y+17,91,34},"Reset kit",Control::Reset,0);
    y+=64;
    auto field=[&](std::string_view label,Control ctl,std::string_view value,bool enabled=true){
      g.line({44,y},{343,y},line,.42f);
      g.text(46,y+21,i18n::tr(label),enabled?muted:dim,Font::Body);
      if(enabled){
        button({172,y+5,29,32},"<",ctl,-1);
        button({315,y+5,29,32},">",ctl,1);
      }
      g.text(258,y+21,i18n::tr(enabled?value:"Covered"),enabled?cream:dim,Font::Bold,Aln::Middle);
      y+=43;
    };
    auto c=current.clothes;
    auto gear=current.gear;
    if(row==1){auto view=(tailoring?femaleSample:current).permitted(Body::Female);c=view.clothes;gear=view.gear;}
    bool soft=c.coat!=Coat::Plate;
    auto& who=models[row<0?0:row];
    if(tailoring){
      for(int i=0;i<4;i++){
        auto slot=Layer(i);
        auto s=(*c.outfit)[slot];
        button({44,y+4,111,38},name(slot),Control::Section,i,i==garment);
        if(row<0){
          g.text(171,y+12,cutName(slot,s),cream,Font::Tiny);
          s=(*femaleSample.clothes.outfit)[slot];
          g.text(171,y+31,cutName(slot,s),muted,Font::Tiny);
        }else g.text(171,y+22,cutName(slot,s),cream,Font::Bold);
        y+=46;
      }
      y+=19;
      auto slot=Layer(garment);
      auto s=(*c.outfit)[slot];
      field(row<0?"Cuts":"Cut",Control::Cut,row<0?std::string("Pair ")+std::to_string(s.cut+1):std::string(cutName(slot,s)));
      auto other=(*femaleSample.clothes.outfit)[slot];
      field("Pattern",Control::Weave,row<0&&s.pattern!=other.pattern?"Mixed":name(s.pattern));
      field("Dye",Control::Colour,row<0&&s.dye!=other.dye?"Mixed":name(s.dye));
      field("Quality",Control::Tier,name(s.tier));
      y+=14;
      field("Try in motion",Control::Activity,std::array{"Walk","Shear","Carry wool","Harvest","Build","Sow","Reap","Carry grain"}[activity]);
      field("Apron",Control::Apron,c.coat==Coat::Apron?"Work":"None");
      field("Belt",Control::Belt,c.belt?"Leather":"None");
    }else{
    field("Hair",Control::Hair,row<0&&models[0].hair!=models[1].hair?"Mixed":who.hair==Hair::Cropped?"Cropped":"Tied",!c.coverage().face);
    field("Beard",Control::Beard,row<0&&models[0].beard!=models[1].beard?"Mixed":std::array{"None","Short","Full"}[int(who.beard)],row!=1&&!c.coverage().face);
    field("Headwear",Control::Hat,std::array{"None","Straw","Cap","Helm","Sallet","Visor"}[int(c.head)]);
    field("Shirt",Control::Shirt,c.shirt==Shirt::Russet?"Russet":"Linen",soft);
    field("Outer layer",Control::Coat,std::array{"None","Apron","Plate"}[int(c.coat)]);
    field("Cloak",Control::Cloak,std::array{"None","Cape","Mantle"}[int(c.cloak)]);
    field("Belt",Control::Belt,c.belt?"Leather":"None",soft);
    field("Hands",Control::Gloves,std::array{"Bare","Leather","Gauntlets"}[int(c.gloves)]);
    field("Legs",Control::Legs,c.cuisses?"Armour":"Hose");
    field("Feet",Control::Boots,c.sabatons?"Sabatons":"Boots");
    field("Main hand",Control::Weapon,std::array{"Empty","Sword","Axe","Spear","Bow","Pick","Hammer"}[int(gear.weapon)]);
    field("Off hand",Control::Shield,std::array{"Empty","Heater","Round","Scutum","Aspis"}[int(gear.shield)],gear.weapon!=Weapon::Bow);
    }
    g.line({44,y},{343,y},line,.42f);
    g.text(195,y+24,i18n::tr("Mouse wheel to zoom"),muted,Font::Label,Aln::Middle);
  }
  x=(g.width-1344)/2;
  float y=g.height-101;
  g.panel({x-12,y,1368,72});
  for(int i=-1;i<10;i++)
    button({x+(i+1)*122,y+13,117,46},i==-1?"Compare":tailoring?clothNames[i]:names[i],Control::Preset,i,outfit==i);
  g.text(g.width*.5f,y-23,i18n::tr("TAB   Hide controls      /      SPACE   Play action      /      LEFT   RIGHT   Turn      /      ESC   Exit"),cream,Font::Label,Aln::Middle);
  return g.finish();
}
} // namespace battle::rts
