#include "field.hpp"

#include "base/check.hpp"
#include "realm/realm.hpp"
#include "land/noise.hpp"
#include <execution>
#include <thread>
#include <bitset>
#include <unordered_map>
#include <stdexcept>

namespace battle {
namespace {
using namespace game;
float relief(float x, float z) {
  float rise = float(smooth(88, 123, std::max(std::abs(x), std::abs(z))));
  return heightAt(x, z) + rise * float(3 + 6 * hills(x * .038, z * .038, 3, 11));
}

double track(double x, double z) {
  const double bend = 2.4 * std::sin(.13 * x) + 1.1 * std::sin(.068 * x);
  const double a = std::abs(z - bend - 3.6);
  const double b = std::abs(.52 * x + .85 * z + 7 + 1.8 * std::cos(.16 * z));
  return std::max(smooth(2.2, .28, std::abs(a - .67)), .84 * smooth(2.4, .1, b));
}

struct Ground {
  static constexpr int side = ISO_CHUNK_TEXELS, count = side * side;
  std::vector<float> heights;
  std::vector<uint8_t> soil;
  std::vector<iso_plant> plants, around, original,meadow;
  std::vector<uint8_t> untouched;
  void wear(int i,int j,std::span<const Track> tracks,bool reset=true) {
    if(reset){soil=untouched;plants=meadow;}else plants=original;
    for(const auto& t:tracks){
      float dx=t.toX-t.x,dz=t.toZ-t.z;
      const float inv=1.f/std::max(dx*dx+dz*dz,1.e-6f);
      float reach=t.width+1;
      if(std::max(t.x,t.toX)+reach < i*32 || std::min(t.x,t.toX)-reach>(i+1)*32 ||
         std::max(t.z,t.toZ)+reach < j*32 || std::min(t.z,t.toZ)-reach>(j+1)*32)continue;
      auto dist2=[&](float x,float z){
        x-=t.x;z-=t.z;
        float s=std::clamp((x*dx+z*dz)*inv,0.f,1.f);
        x-=s*dx;z-=s*dz;
        return x*x+z*z;
      };
      std::erase_if(plants,[&](const iso_plant& p){return dist2(p.x,p.z)<t.width*t.width;});
      for(int k=0;k<count;++k){
        const float x=i*32+(k%side+.5f)/3,z=j*32+(k/side+.5f)/3;
        float d=dist2(x,z);
        if(d>reach*reach)continue;
        float ripple=float(noise(x*1.21,z*1.21,45));
        float tread=float(smooth(t.width+.64,t.width*.62,std::sqrt(d)+.31*ripple));
        float gravel=float(smooth(-.29,.47,ripple))*.63f;
        if(tread<.001f)continue;
        for(int layer=0;layer<2;layer++)for(int a=0;a<4;a++){
          auto& v=soil[(layer*count+k)*4+a];
          float amount=layer==0?(a==2?1-gravel:a==3?gravel:0):0;
          v=uint8_t(v*(1-tread)+255*amount*tread);
        }
      }
    }
  }
  void paint(int i, int j, const std::vector<iso_species>& types,bool town) {
    heights.resize(count * 2);
    soil.resize(count * 8);
    for (int k = 0; k < count; k++) {
      const double x = i * 32 + (k % side + .5) / 3, z = j * 32 + (k / side + .5) / 3;
      const float y = relief(float(x), float(z));
      heights[2 * k] = y;
      heights[2 * k + 1] = -20;
      const double wear = hills(x * .37, z * .37, 3, 54);
      const double trail = track(x, z);
      const double trampled=town?.186*smooth(9.,0.,std::abs(x)+2.3*wear):smooth(21.,3.,std::abs(x)+2.3*wear);
      const double dirt = smooth(.12,.92,std::max(.91*trail,.74*trampled)+.57*wear);
      const double dry = smooth(-.65, .55, hills(x * .099, z * .099, 4, 35) + wear * .3);
      const double stone = .56 * smooth(.16, .86, wear + .47 * trail);
      const int path = int(255 * dirt), gravel = int(path * stone), straw = int((255 - path) * dry);
      soil[k * 4] = uint8_t(255 - path - straw);
      int mud=int((path-gravel)*(.25+.65*trampled)*smooth(-.73,.31,wear+.29));
      soil[count*4+k*4+1]=uint8_t(mud);
      soil[k * 4 + 2] = uint8_t(path - gravel-mud);
      soil[k * 4 + 3] = uint8_t(gravel);
      soil[count * 4 + k * 4 + 2] = uint8_t(straw);
    }
    Random r((i + 5) * 6231 + (j + 5) * 437);
    const auto plant = [&](int kind, double x, double z, double scale, float sink = 0) {
      plants.push_back({float(x), relief(float(x), float(z)) - sink, float(z), float(scale), types[kind],
                        uint32_t(r() * 8), float(r())});
    };
    for (int a = 0; a < 11; a++)
      for (int b = 0; b < 11; b++) {
        double x = i * 32 + (a + .29 + .42 * r()) * 32 / 11, z = j * 32 + (b + .3 + .4 * r()) * 32 / 11;
        double verge = noise(x * .17, z * .17, 3);
        if (track(x, z) < .62 && (town||std::abs(x)>11 || verge<-.24)) {
          plant(verge > .38 ? 2 : verge < -.1 ? 0 : 1, x, z, .93 + .23 * r());
          if (r() < .45) plant(3, x + r(), z + r(), .58 + .39 * r());
        }
        if ((town||std::abs(x)>17) && verge > .12 && r() < .29) {
          const int flower = r() < .45 ? 4 : 5;
          for (int n = 0; n < 6; n++) plant(flower, x + 1.3 * r() - 1, z + 1.3 * r() - 1, .36 + .44 * r());
        }
        const double edge = std::max(std::abs(x), std::abs(z));
        if (edge > 91 && r() < (town?.34:.58)) plant(6 + int(r() * 5), x, z, .62 + .56 * r());
        if (edge > 89 && r() < .53) plant(11, x, z, .5 + 1.3 * r(), .17f);
        if (edge > 89 && r() < .65) plant(12, x, z, .8 + .4 * r());
        if (track(x, z) > .57 && r() < .24) plant(13, x, z, .13 + .24 * r(), .024f);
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
  std::array<Ground,64> ground;
  std::vector<iso_species> types;
  std::unordered_map<int,Patch> patches;
  std::bitset<64> dirty;
  static int chunk(float x,float z){
    return std::clamp(int(std::floor(x/32))+4,0,7)+8*std::clamp(int(std::floor(z/32))+4,0,7);
  }
  void turn(const Patch& p)const {
    if(p.tile>=0)game::check(iso_plant_tilt(engine,p.tile%8-4,p.tile/8-4,p.index,p.angle,p.heading));
  }
};
Landscape::~Landscape()=default;
Landscape::Landscape(iso_engine* engine,iso_frame& frame,const std::function<void()>& pump,bool settlement)
  :state(std::make_unique<State>()){
  state->engine=engine;
  game::createLandscape(engine);
  game::Flora flora(engine);
  std::vector<uint32_t> seeds;
  constexpr const char* catalogue[]{ "trodden","clover","dogstail","redfescue","poppy","cornflower",
      "oak","birch","hawthorn","maple","poplar","boulder","royalfern","riverstone","bilberry",
      "splintered","leaflitter","granite","limestone","wheat","pine","appletree","grapevine","englishivy","breadwheat","fieldbarley","gardenpea","daisy"};
  static_assert(std::size(catalogue)==size_t(FloraKind::Count));
  for(size_t i=0;i<(settlement?std::size(catalogue):size_t(FloraKind::Bilberry));i++)
    seeds.push_back(game::speciesNamed(catalogue[i]));
  flora.sow(seeds);
  auto& types=state->types;
  types.resize(seeds.size());
  while (true) {
    pump();
    bool ready = true;
    for (size_t i = 0; i < types.size(); ++i)
      if (!(types[i] = flora.ready(seeds[i]))) ready = false;
    if (ready) break;
    game::check(iso_render(engine, &frame, nullptr));
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  auto& ground=state->ground;
  std::for_each(std::execution::par, ground.begin(), ground.end(), [&](Ground& g) {
    const int k = int(&g - ground.data());
    g.paint(k % 8 - 4, k / 8 - 4, types,settlement);
    g.original=g.meadow=g.plants;
    g.untouched=g.soil;
  });
  state->dirty.set();
}
void Landscape::reset(std::span<const Track> tracks) {
  auto& s=*state;
  s.patches.clear();
  std::for_each(std::execution::par,s.ground.begin(),s.ground.end(),[&](Ground& g){
    int k=int(&g-s.ground.data());
    g.wear(k%8-4,k/8-4,tracks);
    g.original.swap(g.plants);
    g.plants=g.original;
  });
  s.dirty.set();
}
// A newly founded site only disturbs the tiles intersecting its footprint
// and approach. Keep existing plant handles (including falling trees) live.
void Landscape::addTracks(std::span<const Track> tracks){
  if(tracks.empty())return;
  auto& s=*state;
  std::bitset<64> touched;
  for(auto& t:tracks){
    float pad=t.width+1;
    int lo=State::chunk(std::min(t.x,t.toX)-pad,std::min(t.z,t.toZ)-pad);
    int hi=State::chunk(std::max(t.x,t.toX)+pad,std::max(t.z,t.toZ)+pad);
    for(int z=lo/8;z<=hi/8;z++)for(int x=lo%8;x<=hi%8;x++)touched.set(z*8+x);
  }
  for(int k=0;k<64;k++)if(touched[k]){
    auto& g=s.ground[k];
    g.wear(k%8-4,k/8-4,tracks,false);
    g.original.swap(g.plants);
  }
  s.dirty|=touched;
}
void Landscape::plant(int handle,std::span<const Planting> patch) {
  auto& s=*state;
  auto& p=s.patches[handle];
  for(auto& q:p.stems)s.dirty.set(State::chunk(q.x,q.z));
  p.stems.assign_range(patch);
  p.angle=0;p.tile=-1;
  for(auto& q:patch)s.dirty.set(State::chunk(q.x,q.z));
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
void Landscape::flush() {
  auto& s=*state;
  if(s.dirty.none())return;
  auto& ground=s.ground;
  auto affected=s.dirty;
  for(int k=0;k<64;k++)if(s.dirty[k]){
    ground[k].plants=ground[k].original;
    for(int z=std::max(0,k/8-1);z<=std::min(7,k/8+1);++z)
      for(int x=std::max(0,k%8-1);x<=std::min(7,k%8+1);++x)affected.set(z*8+x);
  }
  for(auto& [id,p]:s.patches)for(const auto& plant:p.stems){
    const int k=State::chunk(plant.x,plant.z);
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
  for (int k = 0; k < 64; k++) if(affected[k]){
    int i = k % 8, j = k / 8;
    Ground& g = ground[k];
    g.around.clear();
    for (int v = std::max(0, j - 1); v <= std::min(7, j + 1); v++)
      for (int u = std::max(0, i - 1); u <= std::min(7, i + 1); u++)
        if (u != i || v != j) g.around.append_range(ground[v * 8 + u].plants);
    chunks.push_back({i - 4, j - 4, g.heights.data(), g.soil.data(), g.plants.data(), uint32_t(g.plants.size()),
                      g.around.data(), uint32_t(g.around.size())});
  }
  game::check(iso_window_show(s.engine,-4,-4,chunks.data(),uint32_t(chunks.size())));
  for(auto& [id,p]:s.patches)if(p.angle && p.tile>=0 && affected[p.tile])s.turn(p);
  s.dirty.reset();
}
void field(iso_engine* engine,iso_frame& frame,const std::function<void()>& pump){
  Landscape view(engine,frame,pump,false);
  view.flush();
}
}  // namespace battle
