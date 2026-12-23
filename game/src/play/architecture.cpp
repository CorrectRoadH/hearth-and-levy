#include "architecture.hpp"
#include "sheep.hpp"
#include "skiffs.hpp"
#include "ram.hpp"
#include "bridges.hpp"
#include "town/community.hpp"
#include <stdexcept>

namespace battle::rts {
using enum Kind;
namespace {
struct Sections {
  Kind kind;
  std::string_view label,sill,walls,roof;
  float width=1,depth=1,height=1;
};
constexpr Sections models[]{
  {Town,"keep","keep-base","keep-wall","keep-top",1.94f,1.92f,1.65f},
  {Town,"forum","forum-base","forum-wall","forum-top",1.76f,2.02f,1.53f},
  {Town,"acropolis","temple-base","temple-wall","temple-top",1.66f,2.14f,1.63f},
  {House,"house","house-sill","house-joinery","house-slate"},
  {House,"villa","villa-base","villa-wall","villa-top"},
  {House,"cottage","cottage-base","cottage-wall","cottage-top"},
  {Hall,"hall","hall-base","hall-wall","hall-top",1.3f,1.2f,1.12f},
  {Manor,"manor","manor-base","manor-wall","manor-top",1.58f,1.6f,1.61f},
  {Market,"market","","stalls","market-roofs",1.37f,1.49f,.97f},
  {Post,"post","","exchange","exchange-roof",1.5f,1.63f,1.f},
  {Farm,"farm","","farm-fence","farm-shed",1.12f,1.24f,.7f},
  {Pasture,"pasture","","pasture-fence","pasture-shelter",1.47f,1.91f,.722f},
  {Weaver,"weaver","","loom-house","loom-canopy",1.04f,1.27f,1.f},
  {Tannery,"tannery","","hide-yard","hide-roof",1.04f,1.28f,.98f},
  {Tailor,"tailor","","tailor-shop","tailor-shade",1.04f,1.26f,.98f},
  {Depot,"mine","","headframe","mine-winches",1.02f,1.09f,.98f},
  {Forge,"forge","forge-base","forge-work","forge-roof",1.29f,1.16f,1.f},
  {Barracks,"barracks","barracks-base","barracks-hall","barracks-roof",1.4f,1.26f,1.15f},
  {Armoury,"armoury","armoury-base","armoury-walls","armoury-roof",1.18f,1.2f,1.12f},
  {Camp,"camp","camp-base","camp-tents","camp-loot",1.46f,1.32f,.76f},
  {Wharf,"wharf","wharf-base","wharf-walls","wharf-roof",1.16f,1.04f,.98f},
  {Range,"range","","bow-yard","bow-shed",1.32f,1.41f,.92f},
  {Tower,"tower","tower-sill","tower-shaft","tower-watch",.69f,.9f,1.71f},
  {Wall,"wall","wall-sill","wall-face","wall-battlement",.61f,.41f,.78f},
  {Palisade,"palisade","","palisade","",.61f,.29f,.77f},
  {Gate,"gate","","gate-leaf","",1.14f,.54f,.91f},
  {Rock,"stone","stone-bank","",""},
  {Ore,"ore","iron-lode","",""}
};

// The timber apron stands 20 cm above the shore. The floating deck
// stays 38 cm above water. Fit six separate board sections between
// them, over the crest of this particular bank, with no buried planks.
template<class Draw>
void landing(const Settings& map,const Basis& shed,const Berth& dock,Draw part){
  const auto quay=shift({dock.quay.x,waterLevel,dock.quay.z})*yaw(dock.heading);
  part("wharf-quay",quay);
  const float start=1.58f,finish=(quay.p-shed.p).dot(shed.z)-1.04f;
  if(finish<=start)return;
  constexpr int segments=6;
  const float length=(finish-start)/segments;
  std::array<float,segments+1> deck{};
  deck[0]=shed.p.y+.2f;
  deck[segments]=waterLevel+.38f;
  for(int i=1;i<segments;++i){
    float& h=deck[i];
    // Carry a straight span above the slope after the last support.
    h=deck[i-1]+(deck[segments]-deck[i-1])/(segments+1-i);
    for(float x:{-.78f,0.f,.78f}){
      const auto p=shed.at({x,0,start+length*i});
      h=std::max(h,waterLevel-waterDepth(map,{p.x,p.z})+.16f);
    }
  }
  for(int i=0;i<segments;++i){
    const float fall=deck[i]-deck[i+1];
    const V centre=shed.at({0,(deck[i]+deck[i+1])*.5f-shed.p.y,start+length*(i+.5f)});
    const auto planks=shift(centre)*yaw(dock.heading)*pitch(std::atan2(fall,length));
    part("wharf-ramp",scaled(planks,1,1,std::sqrt(length*length+fall*fall)+.005f));
  }
}
}
Kind Architecture::model(std::string_view label){
  for(const auto& m:models)if(m.label==label)return m.kind;
  throw std::runtime_error("Unknown building");
}
void Architecture::draw(Actors& scene,const World& w,int local,const Screen& screen,float alpha){
  drawBridges(scene,w,local,screen);
  drawSkiffs(scene,w,local,screen,alpha);
  drawRams(scene,w,local,screen,alpha);
  auto draw=[&](int id){
    const auto& o=w.objects[id];
    if(!o.active()||!w.visible(local,o)||(w.limitedSight(local)&&o.owner!=local&&w.sight[local].at(o.p)!=2))return;
    auto q=screen.project(o.p);
    const float extent=o.kind==Wharf?12.f:o.radius()+2.f;
    float margin=extent*screen.h/screen.cam.view_height;
    if(screen.subject?!screen.inSight(o.p,extent+1.f):(q.x< -margin||q.x>screen.w+margin||q.z< -margin||q.z>screen.h+3*margin))return;
    int faction=o.owner<0?0:architectureStyle(w.faction(o.owner));
    auto it=std::ranges::find(models,o.kind,&Sections::kind);
    if(it==std::end(models))return;
    if(o.kind==Town||o.kind==House)it+=faction;
    auto& m=*it;
    const auto dock=o.kind==Wharf?berth(w.config,o.p):std::nullopt;
    auto at=shift({o.p.x,heightAt(o.p.x,o.p.z),o.p.z})*yaw(dock?dock->heading:o.angle);
    float progress=o.progress();
    V dye=o.owner<0?V{.42f,.117f,.028f}:scene.dyes[o.owner];
    auto part=[&](std::string_view key,Basis root){if(!key.empty())scene.add(scene.art.id(key),root,dye);};
    if(o.kind==Rock||o.kind==Ore){
      float s=.63f+.37f*std::sqrt(std::clamp(o.amount/(o.kind==Rock?1200.f:950.f),0.f,1.f));
      part(m.sill,scaled(at,s,s,s));return;
    }
    if(o.kind==Palisade||o.kind==Gate){
      if(!o.complete()){
        // A pegged line and a stack of timber mark each bay. Avoid one
        // full building scaffold per section straddling a narrow road.
        auto stack=at*shift({0,0,-.52f});
        part("site-material",scaled(stack,.55f,.68f,.62f));
        if(progress<=.41f)part("flag",scaled(at,.69f,.72f,.69f));
      }
      if(progress<=.41f)return;
      if(o.kind==Palisade){
        float height=.973f+.057f*random(o.id+743u);
        part(m.walls,scaled(at,1.f,height,1.f));
      }else{
        // Interpolate both leaves around the actual jambs. Host and guest
        // see the same motion, including a reversal halfway through.
        float open=o.gateAngle(alpha);
        part(m.walls,at*shift({-Object::hinge,0,0})*yaw(open));
        part(m.walls,at*shift({Object::hinge,0,0})*yaw(pi-open));
      }
      return;
    }
    part(m.sill,at);
    if(dock&&progress>.41f)landing(w.config,at,*dock,part);
    // Domestic buildings have local material palettes and no heraldic dye.
    // Share the class sill, then use the correct wall and roof pairing.
    if(residence(o.kind)&&o.housePlan){
      struct Alternate {std::string_view label,wall1,roof1,wall2,roof2;};
      static constexpr Alternate plans[]{
        {"house","house-walls1","house-roof1","house-walls2","house-roof2"},
        {"villa","villa-walls1","villa-roof1","villa-walls2","villa-roof2"},
        {"cottage","cottage-walls1","cottage-roof1","cottage-walls2","cottage-roof2"},
        {"hall","hall-walls1","hall-roof1","hall-walls2","hall-roof2"},
        {"manor","manor-walls1","manor-roof1","manor-walls2","manor-roof2"}
      };
      const auto& design=*std::ranges::find(plans,m.label,&Alternate::label);
      if(progress>.41f)part(o.housePlan==1?design.wall1:design.wall2,at);
      if(progress>.84f)part(o.housePlan==1?design.roof1:design.roof2,at);
    }else{
      if(progress>.41f)part(m.walls,at);
      if(progress>.84f)part(m.roof,at);
    }
    if(!o.complete()){
      auto site=scaled(at,m.width,m.height,m.depth);
      if(progress<.84f)part("site-material",at*shift({0,0,-.58f}));
      if(progress>.08f)part("site-scaffold",site);
      else part("flag",at*shift({-.86f*m.width,.12f,0}));
    }
  };
  for(auto& sheep:w.sheep){
    Point p=sheep.prev+(sheep.p-sheep.prev)*alpha;
    if(w.limitedSight(local)&&sheep.owner!=local&&w.sight[local].at(p)!=2)continue;
    Point q=screen.project(p);
    float margin=1.3f*screen.h/screen.cam.view_height;
    if(screen.subject?!screen.inSight(p,1.5f):(q.x< -margin||q.x>screen.w+margin||q.z< -margin||q.z>screen.h+margin))continue;
    SheepPose pose(sheep,w.tick,alpha);
    scene.add(scene.art.id("ewe"),pose.body,pose.coatColour);
    if(sheep.fleece>0)scene.add(scene.art.id("ewe-fleece"),pose.fleece,pose.coatColour);
    scene.add(scene.art.id("ewe-neck"),pose.neck,pose.coatColour);
    scene.add(scene.art.id("ewe-head"),pose.head,pose.faceColour);
    for(int leg=0;leg<4;++leg){
      scene.add(scene.art.id(leg%2?"ewe-fore":"ewe-hind"),pose.legs[leg].thigh,pose.faceColour);
      scene.add(scene.art.id("ewe-pastern"),pose.legs[leg].pastern,pose.faceColour);
    }
  }
  for(int id:w.structures)draw(id);
  for(int id:w.sources){
    Kind k=w.objects[id].kind;
    if(k==Post||k==Rock||k==Ore)draw(id);
  }
}
} // namespace battle::rts
