#pragma once
#include "terrain.hpp"
#include <iso/iso.h>
#include <functional>
#include <cmath>
#include <memory>
#include <span>
#include <vector>

namespace battle {
namespace rts {struct Settings;}
// TreeGen recipes are loaded once. A match can repopulate the terrain or
// remove a single stand without growing the forest again.
enum class FloraKind {
  Trodden,Clover,Dogstail,Fescue,Poppy,Cornflower,Oak,Birch,Hawthorn,Maple,Poplar,Boulder,Fern,
  Pebble,Bilberry,Stump,LeafLitter,Granite,Limestone,Wheat,Pine,Apple,Grapevine,Ivy,BreadWheat,Barley,GardenPea,Daisy,
  Gorse,Lavender,Reed,Bulrush,Rush,Vernal,Bent,Cocksfoot,Thatch,Count
};
struct Planting {
  FloraKind kind;
  float x,z,scale;
  uint32_t seed;
  float sink=0;
};
enum class Surface { Yard, Path, Market, Cart, Litter, Green, Workshop, Field, Furrow, Worn, Landing };
struct Track {
  float x,z,toX,toZ,width;
  Surface surface=Surface::Yard;
  // A strip also clips the three-metre TreeGen grass patches at its verge.
  bool clipsGrass()const{
    return surface!=Surface::Litter&&surface!=Surface::Worn&&surface!=Surface::Green&&surface!=Surface::Furrow;
  }
  float extent()const{return width+(clipsGrass()?1.72f:1.04f);}
};
struct Landscape {
  // Reports the share of all plants that has grown, before each frame drawn meanwhile.
  Landscape(iso_engine*,iso_frame&,const std::function<void(float)>& progress,bool settlement=true);
  ~Landscape();
  void reset(std::span<const Track> tracks,const rts::Settings* map=nullptr);
  void addTracks(std::span<const Track> tracks);
  // Handle identifies the first stem, which can be felled independently.
  void plant(int handle,std::span<const Planting> patch);
  void tilt(int handle,float angle,float heading);
  void focus(float x,float z);
  void flush();
 private:
  struct State;
  std::unique_ptr<State> state;
};
void field(iso_engine* engine, iso_frame& frame, const std::function<void()>& pump);
}  // namespace battle
