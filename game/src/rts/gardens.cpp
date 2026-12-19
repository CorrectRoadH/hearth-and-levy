#include "woodland.hpp"
#include "field_rows.hpp"
#include "town/ledger.hpp"

namespace battle::rts {
namespace {
// Attach to the local floor of the house, even when the terrain falls
// away under the corner. Positive local Z points towards the street.
struct Plot {
  const Object& site;
  uint32_t seed;
  FieldRows local{site};
  float level=heightAt(site.p.x,site.p.z);
  std::vector<Planting> stems;
  float dice(){return random(++seed);}
  void plant(FloraKind species,float x,float z,float y,float scale,bool align=false){
    Point at=local.at(x,z);
    auto key=hash(++seed);
    if(align)key=(key&~7u)|(int(std::lround(site.angle*4/pi))&7);
    stems.push_back({species,at.x,at.z,scale,key,heightAt(at.x,at.z)-level-y});
  }
  void box(float x,float z,float y){
    for(int i=-2;i<=2;i++){
      auto species=dice()<.31f?FloraKind::Daisy:FloraKind::Poppy;
      plant(species,x+i*.125f,z+.034f*(dice()-.5f),y+.077f,.489f+.18f*dice());
    }
  }
  void hedge(){
    // Low shelter against the rear wall. Root directly in the actual
    // garden soil, staying within the non-walkable part of the plot.
    const bool cottage=site.kind==Kind::House;
    if(cottage&&dice()<.42f)return;
    const auto species=dice()<.61f?FloraKind::Gorse:FloraKind::Lavender;
    const float depth=cottage?1.64f:site.kind==Kind::Hall?1.91f:2.37f;
    int count=cottage?3:site.kind==Kind::Hall?4:6;
    for(int i=0;i<count;++i){
      float x=.438f*(i-.5f*(count-1))+(cottage?.357f:0);
      Point at=local.at(x,-depth+.072f*(dice()-.5f));
      if((at-site.p).sq()>=sq(site.radius()-.17f))continue;
      float scale=.59f+.19f*dice();
      stems.push_back({species,at.x,at.z,scale,hash(++seed),.015f});
    }
  }
  void grow(Faction faction){
    using enum FloraKind;
    const int v=site.housePlan;
    if(site.kind==Kind::Manor){
      if(v==0){
        for(int i:{-1,1})box(i*1.557f,2.018f,.886f);
      }else if(v==1){
        box(1.245f,1.962f,.866f);
        for(float x:{-1.646f,0.f,1.646f})box(x,2.103f,3.04f);
      }else plant(Ivy,-2.33f,1.034f,.013f,1.407f);
    }else if(site.kind==Kind::Hall){
      if(v==0){box(.231f,1.611f,1.052f);box(1.411f,1.611f,1.052f);}
      if(v==1){box(-1.342f,1.597f,1.015f);box(1.342f,1.597f,1.015f);}
      if(v==2)plant(Ivy,-2.073f,.726f,.027f,.935f);
    }else if(architectureStyle(faction)==int(Faction::Medieval)){
      if(!v)box(.854f,1.374f,1.062f);
      if(v==1)box(-.824f,1.44f,.951f);
      if(v==2)for(float x:{-1.217f,1.217f})plant(Daisy,x,1.452f,.311f,.641f);
    }else if(faction==Faction::Rome){
      if(!v)plant(Ivy,1.404f,1.248f,.237f,.972f,true);
      if(v==1)for(float x:{-1.216f,-.798f,-.453f})plant(Poppy,x,1.493f,.252f,.53f);
      if(v==2)plant(Grapevine,1.237f,1.502f,2.571f,.552f,true);
    }else{
      if(!v){
        for(float x:{-1.069f,-.633f,-.197f})plant(Daisy,x,-.944f,2.798f,.538f);
        plant(Ivy,1.082f,.979f,2.744f,.224f);
      }else if(v==1){
        box(-.624f,1.469f,.959f);
        // Live grapevines trained up both sides of the rooftop pergola.
        for(float x:{-1.237f,.702f})for(float z:{-.881f,.579f})
          plant(Grapevine,x,z,2.444f,.767f+.12f*dice(),true);
      }else{
        plant(Grapevine,1.293f,1.728f,.051f,1.032f,true);
      }
    }
  }
  void sow(int stage,int rows){
    using enum FloraKind;
    auto species=site.field.planted==Resource::Peas?GardenPea:
        site.field.planted==Resource::Wheat?BreadWheat:Barley;
    int density=species==GardenPea?11:15;
    for(int j=0;j<FieldRows::count;++j)for(int i=0;i<density;i++){
      float x=(float(i)/(density-1)-.5f)*3.664f+.064f*(dice()-.5f);
      float z=FieldRows::row(j)+.145f*(dice()-.5f);
      float scale=(.903f+.197f*dice())*(.167f+.833f*stage/5.f);
      if(j<FieldRows::count-rows){++seed;continue;}
      plant(species,x,z,.094f,scale);
    }
  }
};
}

void Woodland::cultivated(const World& w,bool fog){
  for(auto it=gardens.begin();it!=gardens.end();){
    int id=it->first;
    if(!w.valid(id)||(fog&&w.sight[local].at(w.objects[id].p)!=2)){
      land.plant(id,{});
      it=gardens.erase(it);
    }else ++it;
  }
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(!b.alive()||!b.complete()||b.owner<0||(fog&&w.sight[local].at(b.p)!=2))continue;
    bool field=b.kind==Kind::Farm&&w.managed;
    if(!field&&!residence(b.kind))continue;
    int stage=0,rows=0,key=1;
    if(field){
      if(b.field.empty()){
        if(gardens.erase(id))land.plant(id,{});
        continue;
      }
      stage=int(b.field.growth(w.tick)*5);
      rows=FieldRows::count;
      if(b.field.mature(w.tick)&&b.amount){
        int full=cropInfo(b.field.planted).yield;
        rows=std::clamp((FieldRows::count*b.amount+full-1)/full,1,FieldRows::count);
      }
      key=1+int(b.field.planted)*100+stage*10+rows;
    }
    auto& prior=gardens[id];
    if(prior==key)continue;
    prior=key;
    Plot plot{b,hash(id+w.config.seed)};
    if(field)plot.sow(stage,rows);
    else{
      plot.grow(w.config.slots[b.owner].faction);
      plot.hedge();
    }
    land.plant(id,plot.stems);
  }
}
} // namespace battle::rts
