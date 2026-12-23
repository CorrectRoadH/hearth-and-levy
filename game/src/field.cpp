#include "field.hpp"
#include "base/parallel.hpp"
#include "terrain_window.hpp"
#include "rts/hydrology.hpp"

#include "base/check.hpp"
#include "realm/realm.hpp"
#include "land/noise.hpp"
#include <array>
#include <thread>
#include <bitset>
#include <unordered_map>
#include <stdexcept>

namespace battle {
namespace {
using namespace game;
using Grid=TerrainWindow;
constexpr int stride=Grid::side;
constexpr float horizon = rts::edge + ISO_CHUNK_METRES;
float relief(float x, float z, bool town) {
  const double start = town ? rts::edge + 1 : 88.;
  float rise = float(smooth(start, town ? horizon - 1. : 123., std::max(std::abs(x), std::abs(z))));
  return heightAt(x, z) + rise * float(3 + 6 * hills(x * .038, z * .038, 3, 11));
}

double track(double x, double z) {
  const double bend = 2.4 * std::sin(.13 * x) + 1.1 * std::sin(.068 * x);
  const double a = std::abs(z - bend - 3.6);
  const double b = std::abs(.52 * x + .85 * z + 7 + 1.8 * std::cos(.16 * z));
  return std::max(smooth(2.2, .28, std::abs(a - .67)), .84 * smooth(2.4, .1, b));
}

// Squared distance to a single rounded brush stroke. Use the same
// projection for both sides of a join, including tie breaks.
struct Stroke {
  float x,z,dx,dz,inv;
  explicit Stroke(const Track& t):x(t.x),z(t.z),dx(t.toX-x),dz(t.toZ-z),
    inv(1.f/std::max(dx*dx+dz*dz,1.e-6f)){}
  float distance2(float a,float b)const{
    a-=x;b-=z;
    float s=std::clamp((a*dx+b*dz)*inv,0.f,1.f);
    a-=s*dx;b-=s*dz;
    return a*a+b*b;
  }
};

struct Ground {
  static constexpr int side = ISO_CHUNK_TEXELS, count = side * side;
  static constexpr float perMetre=float(side)/ISO_CHUNK_METRES;
  std::vector<float> heights;
  std::vector<uint8_t> soil;
  std::vector<iso_plant> plants, around, original,meadow;
  std::array<iso_species,8> grasses{};
  std::vector<uint8_t> untouched;
  bool coastal=false;
  void shore(int i,int j,const rts::Settings* map,const std::vector<iso_species>& types){
    const bool tide=map&&map->map==rts::Map::Estuary;
    if(!tide&&!coastal)return;
    coastal=tide;
    for(int k=0;k<count;++k){
      const float x=i*32+(k%side+.5f)/perMetre,z=j*32+(k/side+.5f)/perMetre;
      float bank=tide?rts::bankDistance(*map,{x,z}):1000.f;
      heights[2*k+1]=tide?rts::waterLevel:-20.f;
      float width=bank<16?rts::bankWidth({x,z}):4.f;
      float& bed=heights[2*k];
      bed=bank>=width?relief(x,z,true):rts::waterLevel-rts::waterDepth(*map,{x,z});
      // Seat the deck on a level, grass-free pocket at each abutment.
      // The ends must remain flush across the full width of the planks.
      if(tide&&bank>0&&std::abs(x)<32.f)for(auto& crossing:rts::bridges(*map)){
        float end=std::abs(x)-crossing.b.x,across=std::abs(z-crossing.a.z);
        if(end>1.5f||across>4.6f)continue;
        float blend=float(smooth(1.5,-.32,end)*smooth(4.6,3.28,across));
        float crown=heightAt(x,crossing.a.z)-.155f;
        bed+=blend*(std::min(bed,crown)-bed);
      }
      if(bank>width+2.f)continue;
      // A foreshore of gravel and silt, with longer beaches on the ocean
      // side. Carry the light sediment under the shallows for refraction.
      const double drift=hills(.23*x,.23*z,3,419);
      float blend=float(smooth(width+1.3,.26*width,bank+1.82*drift));
      float ocean=float(smooth(93.,169.,z));
      float gravel=.12f+.48f*float(smooth(-.31,.44,drift))*(1-.51f*ocean);
      float sand=(1-gravel)*(.48f+.48f*ocean);
      auto mix=[&](int layer,float value){
        auto& c=soil[(layer/4)*count*4+k*4+layer%4];
        c=uint8_t(c*(1-blend)+255.f*value*blend);
      };
      mix(0,0);mix(1,0);mix(2,0);mix(3,gravel);
      mix(4,sand);mix(5,1-gravel-sand);mix(6,0);mix(7,0);
    }
    if(!tide)return;
    auto clearDeck=[&](float x,float z){
      for(auto& span:rts::bridges(*map))
        if(std::abs(x)<span.b.x+1.38f&&std::abs(z-span.a.z)<4.43f)return false;
      return true;
    };
    std::erase_if(plants,[&](const iso_plant& p){
      float bank=rts::bankDistance(*map,{p.x,p.z});
      return (bank<16&&bank<rts::bankWidth({p.x,p.z})+.24f)||!clearDeck(p.x,p.z);
    });
    // Common reed and bulrush grow in pockets of the quieter freshwater
    // shallows. Rushes, dogstail and ferns take the drier upper bank.
    // Leave broad gaps between beds, especially on the open coast.
    Random rng((i+18)*9323+(j+18)*3613);
    for(int n=0;n<1030;++n){
      const float x=float((i+rng())*32),z=float((j+rng())*32);
      float bank=rts::bankDistance(*map,{x,z});
      if(bank<-.89f||bank>14||!clearDeck(x,z))continue;
      const float cut=bank/rts::bankWidth({x,z});
      if(cut>1.f)continue;
      const double patch=hills(.14*x,.14*z,3,321),tidewater=smooth(99.,146.,z);
      const double cluster=hills(.29*x,.29*z,2,733);
      using enum FloraKind;
      FloraKind species;
      float scale,sink;
      if(cut<.28f&&patch+.4*cluster>.045+.53*tidewater){
        species=bank<.42f?(cluster>.06?Bulrush:Reed):Rush;
        scale=float(.42+.35*rng()+.21*patch);
        sink=.055f;
      }else if(cut>.25f&&patch+.33*cut>.16&&rng()<.52+.43*patch-.34*tidewater){
        species=rng()<.33?Fern:Dogstail;
        scale=float(.31+.43*rng());
        sink=.049f;
      }else if(cluster>.19-.11*patch&&rng()<.33-.18*tidewater){
        species=rng()<.65?Boulder:Pebble;
        scale=float((.38+.7*rng())*(species==Boulder?.55:.68));
        sink=.19f;
      }else continue;
      const float y=rts::waterLevel-rts::waterDepth(*map,{x,z})-sink*scale;
      if(plants.size()<ISO_MAX_PLANTS)
        plants.push_back({x,y,z,scale,types[size_t(species)],uint32_t(rng()*8),float(rng())});
    }
  }
  void wear(int i,int j,std::span<const Track> tracks,bool clip=true) {
    for(size_t n=0;n<tracks.size();++n){
      const auto& t=tracks[n];
      const float reach=t.extent();
      if(std::max(t.x,t.toX)+reach < i*32 || std::min(t.x,t.toX)-reach>(i+1)*32 ||
         std::max(t.z,t.toZ)+reach < j*32 || std::min(t.z,t.toZ)-reach>(j+1)*32)continue;
      // At a bend, only the closer stretch should paint the verge. Two
      // overlapping end caps otherwise make a dark disk at each knot.
      const bool road=t.surface==Surface::Cart||t.surface==Surface::Market||
                      t.surface==Surface::Path||t.surface==Surface::Worn;
      auto joins=[](const Track& a,const Track& b){
        return a.surface==b.surface&&a.toX==b.x&&a.toZ==b.z;
      };
      const bool before=road&&n&&joins(tracks[n-1],t);
      const bool after=road&&n+1<tracks.size()&&joins(t,tracks[n+1]);
      const Stroke stroke(t),previous(before?tracks[n-1]:t),next(after?tracks[n+1]:t);
      const float busy=float(smooth(.81,1.21,t.width));
      const float radius=t.surface==Surface::Path?t.width*.90f:t.width;
      if(clip&&t.clipsGrass()){
        // Shrink turf on the verge, rather than erasing whole circles of
        // grass wherever a narrow lane touches a three-metre patch.
        for(auto& p:plants){
          float d=stroke.distance2(p.x,p.z);
          if(d>=reach*reach)continue;
          if(std::ranges::find(grasses,p.species)!=grasses.end()){
            const float verge=road?.48f:.21f;
            const float room=std::sqrt(d)-radius+verge;
            p.scale=std::min(p.scale,std::max(0.f,room*.74f));
          }else if(d<t.width*t.width)p.scale=0;
        }
        std::erase_if(plants,[](const iso_plant& p){return p.scale<.001f;});
      }
      if(t.surface==Surface::Landing)continue; // clear reeds below the gangway without painting water
      // A footpath touches only a small part of its chunk. Bound the
      // raster before evaluating the soil and wheel-rut noise.
      auto texel=[](float v,int chunk){return std::clamp(int((v-chunk*32)*perMetre),0,side-1);};
      int x0=texel(std::min(t.x,t.toX)-reach,i),x1=texel(std::max(t.x,t.toX)+reach,i);
      int z0=texel(std::min(t.z,t.toZ)-reach,j),z1=texel(std::max(t.z,t.toZ)+reach,j);
      for(int v=z0;v<=z1;++v)for(int u=x0;u<=x1;++u){
        int k=u+side*v;
        const float x=i*32+(u+.5f)/perMetre,z=j*32+(v+.5f)/perMetre;
        float d=stroke.distance2(x,z);
        if(d>reach*reach)continue;
        if((before&&previous.distance2(x,z)<=d)||(after&&next.distance2(x,z)<d))continue;
        float ripple=float(hills(x*1.21,z*1.21,2,45));
        // A lane pinches and widens over several metres. Sample in
        // world space so the banks continue across bends and tiles.
        float bank=road?float(noise(.14*x+.064*z,.14*z-.064*x,167)):0.f;
        float shoulder=std::sqrt(d)+.31f*ripple+.14f*float(noise(.61*x-.23*z,.49*z+.27*x,17));
        if(road)shoulder+=bank*(t.surface==Surface::Market?.11f:.26f);
        float tread=float(smooth(radius+(road?.61:.47),radius*(road?.44:.51),shoulder));
        if(tread<.001f)continue;
        float scatter=float(smooth(-.42,.61,ripple));
        float gravel=.26f*scatter,mud=.07f,sand=0,woodland=0,grass=0,straw=0;
        switch(t.surface){
          case Surface::Market:
            gravel=.21f+.21f*scatter;
            sand=.081f;
            break;
          case Surface::Cart:{
            // Hooves pack the wide approach to the keep. On the
            // quieter spurs, grass survives between the wheel tracks.
            float rut=float(smooth(.39,.067,std::abs(std::sqrt(d)-.56+.092*ripple+.065*bank)));
            float centre=.37f+.33f*busy-.13f*bank;
            tread*=centre+(1-centre)*rut;
            mud=.068f+.43f*rut;
            gravel=.09f+.21f*scatter+.054f*busy;
            break;
          }
          case Surface::Path:
            tread*=.85f-.105f*bank;
            mud=.12f+.15f*(1-scatter);
            gravel=.117f*scatter;
            sand=.073f;
            break;
          case Surface::Litter:
            woodland=.67f+.19f*scatter;
            gravel=0;
            tread*=.73f;
            break;
          case Surface::Green:
            grass=.64f+.15f*scatter;
            straw=.16f;
            gravel=mud=0;
            break;
          case Surface::Workshop:
            gravel=.13f+.20f*scatter;
            mud=.30f+.10f*(1-scatter);
            woodland=.11f;
            break;
          case Surface::Field:
            mud=.31f+.06f*scatter;
            gravel=.037f;
            woodland=.09f;
            break;
          case Surface::Furrow:
            tread=float(smooth(.34,.05,std::sqrt(d)));
            gravel=.025f;
            mud=.53f+.078f*scatter;
            break;
          case Surface::Worn:
            // Successive bands compact the centre of a frequently used
            // path. A new observer receives the same coats in one pass.
            tread*=.42f;
            gravel=.14f+.075f*scatter;
            mud=.35f+.115f*(1-scatter);
            break;
          case Surface::Landing:
          case Surface::Yard:break;
        }
        float weights[8]{grass,woodland,1-grass-woodland-gravel-mud-sand-straw,gravel,sand,mud,straw};
        for(int layer=0;layer<2;layer++)for(int a=0;a<4;a++){
          auto& channel=soil[(layer*count+k)*4+a];
          channel=uint8_t(channel*(1-tread)+255*weights[4*layer+a]*tread+.5f);
        }
      }
    }
  }
  void sowMeadow(int i,int j,const std::vector<iso_species>& types){
    std::copy_n(types.begin(),4,grasses.begin());
    std::copy_n(types.begin()+size_t(FloraKind::Vernal),4,grasses.begin()+4);
    // Turf from TreeGen is about three metres wide. Overlap and turn the
    // patches, using the same world-space dry banks as the soil below.
    // A cell has one owner even at a negative chunk boundary.
    constexpr double spacing=1.71;
    auto first=[](int n){return int(std::floor(n*32/spacing));};
    for(int b=first(j);b<=first(j+1);++b)for(int a=first(i);a<=first(i+1);++a){
      auto luck=[&](int salt){return game::hash(a,b,433+salt);};
      const double x=(a+.13+.74*luck(1))*spacing,z=(b+.13+.74*luck(2))*spacing;
      if(x<i*32||x>=(i+1)*32||z<j*32||z>=(j+1)*32)continue;
      const double dry=smooth(-.47,.74,hills(.099*x,.099*z,4,35));
      const double lush=.5+.5*hills(x*.176,z*.176,3,311);
      const double cover=clamp(.57*lush+.43*(1-dry)+.24*(luck(4)-.5));
      const double swath=hills(.065*x,.053*z,3,931);
      const double group=swath+.31*(luck(10)-.5);
      // Sweeps of vernal grass follow dry banks. Moist pockets carry
      // longer, arching cocksfoot above the fine fescue understory.
      const int kind=cover<.28?(group<.08?7:0):
                     cover<.46?(group<-.19?0:group>.18?4:3):
                     cover<.67?(group<-.27?5:group>.23?2:3):
                     group<-.14?1:group>.12?6:5;
      const double scale=(.73+.48*cover)*(.84+.38*luck(5)+.27*swath);
      const double tint=clamp(.09+.45*dry+.35*luck(6)+.18*(lush-.5));
      const float bed=relief(float(x),float(z),true);
      plants.push_back({float(x),bed-.006f,float(z),float(scale),
                        grasses[kind],uint32_t(luck(7)*8),float(tint)});
      if(luck(8)<.16+.26*std::abs(swath)){
        const double dx=x+.68*(luck(11)-.5),dz=z+.68*(luck(12)-.5);
        const double tuft=(.35+.42*luck(13))*(.93+.35*cover);
        const int accent=dry>.66?4:swath>.13?6:cover<.48?7:2;
        plants.push_back({float(dx),relief(float(dx),float(dz),true)-.009f,float(dz),float(tuft),
                          grasses[accent],uint32_t(luck(9)*8),float(luck(14))});
      }
    }
  }
  void paint(int i, int j, const std::vector<iso_species>& types,bool town) {
    heights.resize(count * 2);
    soil.resize(count * 8);
    for (int k = 0; k < count; k++) {
      const double x = i * 32 + (k % side + .5) / 3, z = j * 32 + (k / side + .5) / 3;
      const float y = relief(float(x), float(z),town);
      heights[2 * k] = y;
      heights[2 * k + 1] = -20;
      const double wear = hills(x * .37, z * .37, 3, 54);
      const double trail=town?0.:track(x,z);
      const double trampled=town?0.:smooth(21.,3.,std::abs(x)+2.3*wear);
      const double dirt = smooth(.12,.92,std::max(.91*trail,.74*trampled)+.57*wear);
      const double bank=hills(x*.099,z*.099,4,35);
      const double dry=town?.04+.72*smooth(-.47,.74,bank+wear*.21):smooth(-.65,.55,bank+wear*.3);
      const double stone = .56 * smooth(.16, .86, wear + .47 * trail);
      const int path = int(255 * dirt), gravel = int(path * stone), straw = int((255 - path) * dry);
      soil[k * 4] = uint8_t(255 - path - straw);
      int mud=int((path-gravel)*(.25+.65*trampled)*smooth(-.73,.31,wear+.29));
      soil[count*4+k*4+1]=uint8_t(mud);
      soil[k * 4 + 2] = uint8_t(path - gravel-mud);
      soil[k * 4 + 3] = uint8_t(gravel);
      soil[count * 4 + k * 4 + 2] = uint8_t(straw);
      if(town&&y>2.f){
        const double broken=smooth(2.,10.,y)*smooth(-.18,.54,wear+.61*bank);
        int alpine=int((255-path)*broken*.78);
        int faded=std::min(straw,int(alpine*dry));
        soil[count*4+k*4+3]=uint8_t(alpine);
        soil[count*4+k*4+2]=uint8_t(straw-faded);
        soil[k*4]=uint8_t(255-path-straw-alpine+faded);
      }
    }
    if(town)sowMeadow(i,j,types);
    Random r((i + 5) * 6231 + (j + 5) * 437);
    const auto plant = [&](int kind, double x, double z, double scale, float sink = 0) {
      plants.push_back({float(x), relief(float(x), float(z),town) - sink, float(z), float(scale), types[kind],
                        uint32_t(r() * 8), float(r())});
    };
    for (int a = 0; a < 11; a++)
      for (int b = 0; b < 11; b++) {
        double x=i*32+(a+.5+(town?.93:.42)*(r()-.5))*32/11;
        double z=j*32+(b+.5+(town?.93:.4)*(r()-.5))*32/11;
        double verge = noise(x * .17, z * .17, 3);
        if (!town&&track(x,z)<.62&&(std::abs(x)>11||verge<-.24)) {
          plant(verge > .38 ? 2 : verge < -.1 ? 0 : 1, x, z, .93 + .23 * r());
          if (r() < .45) plant(3, x + r(), z + r(), .58 + .39 * r());
        }
        if (town&&verge>.19&&r()<.28) {
          const int flower=verge>.49?int(FloraKind::Daisy):r()<.45?4:5;
          const double bearing=game::pi*2*r(),dx=std::cos(bearing),dz=std::sin(bearing);
          const int heads=3+int(7*r());
          for(int n=0;n<heads;++n){
            const double along=3.8*r()-1.9,across=1.2*r()-.6;
            plant(flower,x+dx*along-dz*across,z+dz*along+dx*across,.33+.43*r());
          }
        }else if(!town&&std::abs(x)>17&&verge>.12&&r()<.29){
          const int flower=r()<.45?4:5;
          for(int n=0;n<6;n++)plant(flower,x+1.3*r()-1,z+1.3*r()-1,.36+.44*r());
        }
        const double edge = std::max(std::abs(x), std::abs(z));
        const double fringe=town?rts::edge+2.75+2.14*hills(x*.17,z*.17,3,37):89.;
        if (edge > fringe + 2 && r() < (town?.48:.58)) plant(6 + int(r() * 5), x, z, .62 + .56 * r());
        if (edge > fringe && r() < .53) plant(11, x, z, .5 + 1.3 * r(), .17f);
        if (edge > fringe && r() < .65) plant(12, x, z, .8 + .4 * r());
        if ((town?verge<-.43:track(x,z)>.57) && r()<.24) plant(13,x,z,.13+.24*r(),.024f);
      }
  }
};
}  // namespace

struct Landscape::State {
  struct Patch {
    std::vector<Planting> stems;
    int tile=-1;
    uint32_t index=0;
    float angle=0,heading=0;
  };
  iso_engine* engine=nullptr;
  Grid window;
  std::array<Ground,Grid::total> ground;
  std::vector<iso_species> types;
  std::unordered_map<int,Patch> patches;
  Grid::Tiles dirty,repaint;
  void turn(const Patch& p)const {
    if(p.tile>=0&&window.live[p.tile]&&!window.arrivals[p.tile])
      game::check(iso_plant_tilt(engine,Grid::column(p.tile),Grid::row(p.tile),p.index,p.angle,p.heading));
  }
};
Landscape::~Landscape()=default;
Landscape::Landscape(iso_engine* engine,iso_frame& frame,const std::function<void(float)>& progress,bool settlement)
  :state(std::make_unique<State>()){
  state->engine=engine;
  game::createLandscape(engine);
  game::Flora flora(engine);
  std::vector<uint32_t> seeds;
  constexpr const char* catalogue[]{ "trodden","clover","dogstail","redfescue","poppy","cornflower",
      "oak","birch","hawthorn","maple","poplar","boulder","royalfern","riverstone","bilberry",
      "splintered","leaflitter","granite","limestone","wheat","pine","appletree","grapevine","englishivy","breadwheat","fieldbarley","gardenpea","daisy",
      "gorse","lavender","reed","bulrush","rush","vernal","bent","cocksfoot","thatch"};
  static_assert(std::size(catalogue)==size_t(FloraKind::Count));
  for(size_t i=0;i<(settlement?std::size(catalogue):size_t(FloraKind::Bilberry));i++)
    seeds.push_back(game::speciesNamed(catalogue[i]));
  flora.sow(seeds);
  auto& types=state->types;
  types.resize(seeds.size());
  while (true) {
    size_t grown = 0;
    for (size_t i = 0; i < types.size(); ++i) grown += (types[i] = flora.ready(seeds[i])) != 0;
    progress(float(grown) / float(types.size()));
    game::check(iso_render(engine, &frame, nullptr));
    if (grown == types.size()) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(8));
  }
  auto& ground=state->ground;
  game::inParallel(ground, [&](Ground& g) {
    const int k = int(&g - ground.data());
    if(!settlement&&!state->window.live[k])return;
    g.paint(Grid::column(k),Grid::row(k),types,settlement);
    g.original=g.meadow=g.plants;
    g.untouched=g.soil;
  });
  state->dirty.set();
}
void Landscape::reset(std::span<const Track> tracks,const rts::Settings* map) {
  auto& s=*state;
  s.patches.clear();
  game::inParallel(s.ground, [&](Ground& g){
    int k=int(&g-s.ground.data());
    if(g.heights.empty())return;
    g.soil=g.untouched;
    g.plants=g.meadow;
    g.shore(Grid::column(k),Grid::row(k),map,s.types);
    g.wear(Grid::column(k),Grid::row(k),tracks);
    g.original=g.plants;
  });
  s.dirty.set();
}
// A newly founded site only disturbs the tiles intersecting its footprint
// and approach. Keep existing plant handles (including falling trees) live.
void Landscape::addTracks(std::span<const Track> tracks){
  if(tracks.empty())return;
  auto& s=*state;
  Grid::Tiles touched,clip;
  for(auto& t:tracks){
    float pad=t.extent();
    int lo=Grid::tile(std::min(t.x,t.toX)-pad,std::min(t.z,t.toZ)-pad);
    int hi=Grid::tile(std::max(t.x,t.toX)+pad,std::max(t.z,t.toZ)+pad);
    for(int z=lo/stride;z<=hi/stride;z++)for(int x=lo%stride;x<=hi%stride;x++){
      touched.set(z*stride+x);
      if(t.clipsGrass())clip.set(z*stride+x);
    }
  }
  for(int k=0;k<Grid::total;k++)if(touched[k]){
    auto& g=s.ground[k];
    if(clip[k])g.plants=g.original;
    g.wear(Grid::column(k),Grid::row(k),tracks,clip[k]);
    if(clip[k])g.original.swap(g.plants);
  }
  s.dirty|=clip;
  s.repaint|=touched;
}
void Landscape::plant(int handle,std::span<const Planting> patch) {
  auto& s=*state;
  auto& p=s.patches[handle];
  for(auto& q:p.stems)s.dirty.set(Grid::tile(q.x,q.z));
  p.stems.assign(patch.begin(),patch.end());
  p.angle=0;p.tile=-1;
  for(auto& q:patch)s.dirty.set(Grid::tile(q.x,q.z));
  if(patch.empty())s.patches.erase(handle);
}
void Landscape::tilt(int handle,float angle,float heading) {
  auto found=state->patches.find(handle);
  if(found==state->patches.end())return;
  auto& p=found->second;
  if(p.angle==angle&&p.heading==heading)return;
  p.angle=angle;p.heading=heading;
  if(p.tile>=0&&!state->dirty[p.tile])state->turn(p);
}
void Landscape::focus(float x,float z){state->window.focus(x,z);}
void Landscape::flush() {
  auto& s=*state;
  auto& window=s.window;
  if(s.dirty.none()&&s.repaint.none()&&window.arrivals.none())return;
  auto& ground=s.ground;
  // Only changes to plant geometry require rebuilding neighbouring
  // chunks. Wear affects one soil tile and preserves every plant index.
  auto affected=s.dirty|s.repaint|window.arrivals;
  for(int k=0;k<Grid::total;k++)if(s.dirty[k]){
    ground[k].plants=ground[k].original;
    for(int z=std::max(0,k/stride-1);z<=std::min(stride-1,k/stride+1);++z)
      for(int x=std::max(0,k%stride-1);x<=std::min(stride-1,k%stride+1);++x)
        affected.set(z*stride+x);
  }
  affected&=window.live;
  for(auto& [id,p]:s.patches)for(const auto& plant:p.stems){
    const int k=Grid::tile(plant.x,plant.z);
    if(!s.dirty[k])continue;
    auto& tile=ground[k].plants;
    if(&plant==p.stems.data()){
      p.tile=k;
      p.index=uint32_t(tile.size());
    }
    tile.push_back({plant.x,heightAt(plant.x,plant.z)-plant.sink,plant.z,plant.scale,s.types.at(size_t(plant.kind)),
       plant.seed%8,((plant.seed>>8)&0xffff)/65535.f});
    if(tile.size()>ISO_MAX_PLANTS)throw std::runtime_error("The terrain tile exceeds its plant budget.");
  }
  std::vector<iso_chunk> chunks;
  for (int k = 0; k < Grid::total; k++) if(affected[k]){
    int i=k%stride,j=k/stride;
    Ground& g = ground[k];
    g.around.clear();
    for (int v = std::max(0, j - 1); v <= std::min(stride-1,j+1); v++)
      for (int u = std::max(0, i - 1); u <= std::min(stride-1,i+1); u++)
        if (u != i || v != j) {
          const auto& next = ground[v*stride+u].plants;
          g.around.insert(g.around.end(), next.begin(), next.end());
        }
    chunks.push_back({Grid::column(k),Grid::row(k), g.heights.data(), g.soil.data(), g.plants.data(), uint32_t(g.plants.size()),
                      g.around.data(), uint32_t(g.around.size())});
  }
  if(!chunks.empty())
    game::check(iso_window_show(s.engine,window.left,window.back,chunks.data(),uint32_t(chunks.size())));
  window.arrivals.reset();
  for(auto& [id,p]:s.patches)if(p.angle && p.tile>=0 && affected[p.tile])s.turn(p);
  s.dirty.reset();
  s.repaint.reset();
}
void field(iso_engine* engine,iso_frame& frame,const std::function<void()>& pump){
  Landscape view(engine,frame,[&](float){pump();},false);
  view.flush();
}
}  // namespace battle
