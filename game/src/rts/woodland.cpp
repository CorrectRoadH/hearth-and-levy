#include "woodland.hpp"

namespace battle::rts {
namespace {
using enum FloraKind;
using Kind::Tree;
using Kind::Berries;
using Kind::Crag;
using Kind::Farm;
using Kind::Wall;
std::vector<Planting> planting(const Object& o,uint32_t seed,bool empty) {
  std::vector<Planting> group;
  auto dice=[&](){return random(++seed);};
  auto part=[&](FloraKind kind,Point at,float scale,float sink=0.f){
    group.push_back({kind,at.x,at.z,scale,hash(++seed),sink});
  };
  auto ring=[&](float angle,float r){return o.p+Point{std::sin(angle),std::cos(angle)}*r;};
  if(o.kind==Tree){
    const float form=dice();
    // Keep actual, full-resolution branching and leaves at every zoom.
    // The young trees have smaller crowns where the timberline meets a town.
    FloraKind kind=form<.31f?Oak:form<.57f?Birch:form<.7f?Hawthorn:
                   form<.82f?Pine:form<.9f?Poplar:form<.956f?Apple:Maple;
    float size=(kind==Hawthorn||kind==Apple?.97f:kind==Oak?.454f:kind==Poplar?.449f:.501f)
               *(.807f+.411f*dice());
    if(!empty&&o.amount<=24)size*=.76f;
    part(empty?Stump:kind,o.p,empty?.33f+.21f*dice():size,.039f);
    part(LeafLitter,o.p,.75f+dice()*.46f,.006f);
    for(int i=0;i<(empty?0:3);++i){
      const Point at=ring(2*pi*dice(),.31f+dice()*.73f);
      part(i==0?Fern:Clover,at,i==0?.204f+.251f*dice():.38f+.24f*dice(),.009f);
    }
  }else if(o.kind==Berries && !empty){
    part(Bilberry,o.p,1.79f,.046f);
    for(int i=0;i<10;++i){
      Point at=ring(o.angle+2.4f*i,.33f*std::sqrt(float(i+1)));
      part(Bilberry,at,1.08f+.65f*dice(),.037f);
    }
    for(int i=0;i<3;++i)part(Poppy,ring(2*pi*dice(),1.14f),.61f+.276f*dice());
  }else if(o.kind==Crag){
    part(Granite,o.p,3.7f+.94f*dice(),.45f);
    for(int i=0;i<15;++i){
      const float t=(i+.5f)/15;
      Point at=ring(i*2.4f+o.angle,2.81f*std::sqrt(t));
      part(i%4==1?Limestone:Boulder,at,(2.93f-2.64f*t)*(.85f+.44f*dice()),.172f);
      if(i%3==0)part(Fern,ring(i*2.4f+o.angle,2.96f),.72f+.3f*dice(),.01f);
    }
  }else if(o.kind==Farm && !empty){
    for(float x:{-1.f,1.f})for(float z:{-1.f,1.f})
       part(Wheat,o.p+Point{x*.912f,z*.893f},.645f+.023f*dice(),-.039f);
  }
  return group;
}
}
void Woodland::roads(const World& w,std::vector<Track>& tracks){
  clearedSites.resize(w.objects.size());
  for(int id:w.structures){
    const auto& o=w.objects[id];
    if(clearedSites[id]||!o.alive())continue;
    if(local>=0&&o.owner!=local&&w.config.fog&&w.sight[local].at(o.p)!=2)continue;
    clearedSites[id]=1;
    auto p=o.p;
    auto to=o.owner>=0&&(local<0||local==o.owner)?w.sides[o.owner].capital:p;
    tracks.push_back({p.x,p.z,p.x,p.z,o.radius()*1.087f});
    auto length=distance(to,p);
    if(length>.1f&&length<18&&o.kind!=Wall)tracks.push_back({p.x,p.z,to.x,to.z,1.124f});
  }
}
void Woodland::populate(const World& w){
  current=&w;
  stands.clear();known.clear();gardens.clear();clearedSites.clear();fallen=0;lastTick=-1;
  std::vector<Track> tracks;
  roads(w,tracks);
  for(const auto& realm:w.sides)if(realm.base&&(local<0||&realm==&w.sides[local])){
    auto p=realm.capital;
    // The cart track meanders on the journey out of a town.
    Point previous=p;
    for(int i=1;i<=7;++i){
      auto to=p*(1-i/7.f)+Point{0,1.65f*std::sin(1.29f*i)};
      tracks.push_back({previous.x,previous.z,to.x,to.z,1.14f});
      previous=to;
    }
  }
  land.reset(tracks);
}
void Woodland::update(const World& w,float alpha,int localPlayer){
  if(current!=&w||lastTick>w.tick||local!=localPlayer){
    local=localPlayer;
    populate(w);
  }
  bool fog=local>=0&&w.config.fog;
  if(lastTick!=w.tick){
    if(lastTick>=0){
      std::vector<Track> tracks;
      roads(w,tracks);
      land.addTracks(tracks);
    }
    cultivated(w,fog);
    known.resize(w.objects.size());
    auto track=[&](const Object& o){
      if(!o.id||known[o.id]||(fog&&w.sight[local].at(o.p)!=2))return;
      if(o.kind==Farm&&w.managed)return;
      if(o.kind!=Tree&&o.kind!=Berries&&o.kind!=Crag&&o.kind!=Farm)return;
      known[o.id]=1;
      bool empty=o.kind==Farm?!o.alive()||!o.complete():!o.alive()&&(o.kind!=Tree||w.tick-o.killed>34);
      stands.push_back({o.id,empty});
      if(empty&&o.kind==Tree)++fallen;
      land.plant(o.id,planting(o,hash(o.id+w.config.seed),empty));
    };
    if(lastTick<0){
      for(const auto& o:w.objects)track(o);
    }else{
      for(int id:w.sources)track(w.objects[id]);
      for(int id:w.structures)track(w.objects[id]);
    }
  }
  for(auto& entry:stands){
    const Object& o=w.objects[entry.id];
    // Losing sight of a stand is not a harvest. Apply the latest host
    // state when it comes back into sight, including for a joining guest.
    if(fog&&w.sight[local].at(o.p)!=2)continue;
    if(o.kind==Farm){
      bool empty=!o.alive()||!o.complete();
      if(entry.exhausted==empty)continue;
      entry.exhausted=empty;
      land.plant(o.id,planting(o,hash(o.id+w.config.seed),empty));
      continue;
    }
    if(entry.exhausted&&o.kind==Tree&&o.alive()){
      entry.exhausted=false;
      entry.cut=-1;
      --fallen;
      land.plant(o.id,planting(o,hash(o.id+w.config.seed),false));
      land.tilt(o.id,0.f,o.angle);
    }
    if(entry.exhausted||o.alive())continue;
    if(o.kind==Tree){
      if(entry.cut<0)entry.cut=o.killed<0?w.tick:o.killed;
      float t=std::max(0.f,w.tick-1+alpha-entry.cut)*tickSeconds;
      if(t<1.70f){
        const float s=std::min(1.f,t/1.334f);
        const float settle=.086f*wave(t,1.334f,1.431f,1.629f);
        land.tilt(o.id,1.485f*s*s*(.31f+.69f*s)-settle,o.angle);
        continue;
      }
      ++fallen;
    }
    entry.exhausted=true;
    land.plant(o.id,planting(o,hash(o.id+w.config.seed),true));
  }
  land.flush();
  lastTick=w.tick;
}
} // namespace battle::rts
