#include "woodland.hpp"
#include "field_rows.hpp"
#include "homes.hpp"
#include "hydrology.hpp"
#include "town/layout.hpp"

namespace battle::rts {
namespace {
using enum FloraKind;
using Kind::Tree;
using Kind::Berries;
using Kind::Crag;
using Kind::Farm;
std::vector<Planting> planting(const Object& o,const Settings& config,bool empty) {
  uint32_t seed=hash(o.id+config.seed);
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
    // Younger trees at the lip of the clearing leave the first arrivals
    // visible from above. Use only the public seed and regions, so hosts
    // and guests see identical crowns even before a town is discovered.
    if(config.map!=Map::Frontier){
      const auto regions=config.startingRegions();
      float metres=16.f;
      for(int i=0,n=config.count();i<n;++i)metres=std::min(metres,distance(o.p,regions[i]));
      size*=.68f+.32f*ease((metres-10.4f)/5.6f);
    }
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
namespace {
void groundAtSite(const Settings& settings,const Object& b,std::vector<Track>& tracks){
  auto mark=[&](Point a,Point end,float width,Surface surface){
    tracks.push_back({a.x,a.z,end.x,end.z,width,surface});
  };
  if(b.kind==Kind::Farm){
    const FieldRows bed(b);
    mark(bed.at(-.48f,0),bed.at(.48f,0),1.84f,Surface::Field);
    for(int row=0;row<FieldRows::count;++row){
      const float z=FieldRows::row(row);
      mark(bed.at(-1.86f,z),bed.at(1.86f,z),.16f,Surface::Furrow);
    }
    return;
  }
  if(b.kind==Kind::Wharf)if(auto dock=berth(settings,b.p)){
    mark(b.p,dock->quay,1.24f,Surface::Landing);
    const auto across=right((dock->quay-b.p).unit())*1.6f;
    mark(dock->quay-across,dock->quay+across,1.75f,Surface::Landing);
  }
  const bool craft=b.kind==Kind::Forge||b.kind==Kind::Tannery||b.kind==Kind::Workshop||b.kind==Kind::Armoury;
  const auto surface=craft?Surface::Workshop:b.kind==Kind::Market?Surface::Market:
                     b.kind==Kind::Pasture?Surface::Green:Surface::Yard;
  mark(b.p,b.p,b.radius()*1.046f,surface);
  if(b.kind==Kind::Town){
    // Leave a common of short turf beside the keep. The gate road and
    // the market lane leave from opposite sides of this open ground.
    const District d(b.p);
    mark(d.at(2.47f,5.12f),d.at(-4.37f,4.98f),2.25f,Surface::Green);
    mark(d.at(5.47f,-2.25f),d.at(6.5f,-2.02f),1.36f,Surface::Green);
  }
  if(b.kind==Kind::Market){
    // The market has an apron for the stalls, wider than a passing cart.
    const FieldRows stall(b);
    mark(stall.at(-1.84f,2.67f),stall.at(1.84f,2.67f),1.97f,Surface::Market);
  }
  if(b.kind==Kind::Gate){
    Point axis{std::sin(b.angle),std::cos(b.angle)};
    mark(b.p-axis*2.8f,b.p+axis*2.8f,1.29f,Surface::Cart);
  }
}
}

void Woodland::roads(const World& w,std::vector<Track>& tracks){
  clearedSites.resize(w.objects.size());
  // A new foundation is immediate. Batch later colour changes into no
  // more than two streets per second rather than refreshing every frame.
  constexpr uint8_t yard=1, paved=2, done=paved+3;
  int repaint=lastTick>=0&&w.tick/tickRate!=lastTick/tickRate?2:0;
  for(int id:w.structures){
    const auto& o=w.objects[id];
    auto& stage=clearedSites[id];
    if(stage==done||!o.alive())continue;
    if(o.owner!=local&&w.limitedSight(local)&&w.sight[local].at(o.p)!=2)continue;
    if(!stage){
      groundAtSite(w.config,o,tracks);
      stage=yard;
      if(!w.managed&&o.owner>=0&&!fortification(o.kind)&&(local<0||local==o.owner)){
        const auto capital=w.sides[o.owner].capital;
        if(distance(o.p,capital)<18.f)
          tracks.push_back({o.p.x,o.p.z,capital.x,capital.z,1.12f,Surface::Path});
      }
      if(fortification(o.kind)||!w.managed){stage=done;continue;}
    }
    const int target=paved+wearGrade(o);
    if(stage>=target||o.street.size()<2||(stage>=paved&&!repaint))continue;
    if(w.limitedSight(local)&&!seenStreet(o,w.sight[local],local))continue;
    if(stage>=paved)--repaint;
    auto surface=o.kind==Kind::Town||o.kind==Kind::Market?Surface::Market:Surface::Path;
    float width=streetWidth(o.kind);
    // The first segment reaches right across the threshold. The following
    // knots are the very same lane that the host marked for navigation.
    while(stage<target){
      const int grade=++stage-paved;
      Point a=residence(o.kind)?homeDoor(o,w.config.slots[o.owner].faction):o.p;
      float span=grade?width*(.43f+.14f*grade):width;
      bool threshold=true;
      for(auto b:o.street){
        bool lane=!threshold&&(o.kind==Kind::Farm||o.kind==Kind::Pasture);
        auto soil=grade?Surface::Worn:lane?Surface::Cart:surface;
        float extent=lane&&!grade?1.21f:span;
        tracks.push_back({a.x,a.z,b.x,b.z,extent,soil});
        a=b;
        threshold=false;
      }
    }
  }
}
void Woodland::populate(const World& w){
  current=&w;
  stands.clear();known.clear();gardens.clear();clearedSites.clear();fallen=0;lastTick=-1;
  std::vector<Track> tracks;
  for(const auto& lane:highways(w.config))
    tracks.push_back({lane.a.x,lane.a.z,lane.b.x,lane.b.z,lane.width,Surface::Cart});
  roads(w,tracks);
  land.reset(tracks,&w.config);
  // Seed only the crown, on the very same handle as the harvestable tree.
  // First sight replaces it with the full planting or a stump. Subsequent
  // changes remain behind the observer's fog of war.
  if(local>=0&&!w.canopy.empty()){
    Object silhouette;
    silhouette.kind=Tree;
    for(const auto& tree:w.canopy){
      if(w.sight[local].at(tree.p)==2)continue;
      silhouette.p=tree.p;
      silhouette.id=tree.id;
      silhouette.amount=tree.young?1:185;
      const auto patch=planting(silhouette,w.config,false);
      land.plant(tree.id,std::span(patch).first(1));
    }
  }
}
void Woodland::update(const World& w,float alpha,int localPlayer){
  if(current!=&w||lastTick>w.tick||local!=localPlayer){
    local=localPlayer;
    populate(w);
  }
  bool fog=w.limitedSight(local);
  if(lastTick!=w.tick){
    std::vector<Track> tracks;
    if(lastTick>=0){
      roads(w,tracks);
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
      if(o.kind==Tree||o.kind==Berries)
        tracks.push_back({o.p.x,o.p.z,o.p.x,o.p.z,o.kind==Tree?1.35f:1.08f,Surface::Litter});
      land.plant(o.id,planting(o,w.config,empty));
    };
    if(lastTick<0){
      for(const auto& o:w.objects)track(o);
    }else{
      for(int id:w.sources)track(w.objects[id]);
      for(int id:w.structures)track(w.objects[id]);
    }
    land.addTracks(tracks);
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
      land.plant(o.id,planting(o,w.config,empty));
      continue;
    }
    if(entry.exhausted&&o.kind==Tree&&o.alive()){
      entry.exhausted=false;
      entry.cut=-1;
      --fallen;
      land.plant(o.id,planting(o,w.config,false));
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
    land.plant(o.id,planting(o,w.config,true));
  }
  land.flush();
  lastTick=w.tick;
}
} // namespace battle::rts
