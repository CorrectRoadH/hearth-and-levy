#pragma once
#include <iso/iso.h>
#include <functional>
#include <cmath>
#include <memory>
#include <span>
#include <vector>

namespace battle {
inline float heightAt(float x, float z) {
  return .24f * std::sin(x * .124f + z * .055f) + .18f * std::cos(z * .203f - x * .041f) +
         .045f * std::sin(x * .7f + z * .48f);
}
// TreeGen recipes are loaded once. A match can repopulate the terrain or
// remove a single stand without growing the forest again.
enum class FloraKind {
  Trodden,Clover,Dogstail,Fescue,Poppy,Cornflower,Oak,Birch,Hawthorn,Maple,Poplar,Boulder,Fern,
  Pebble,Bilberry,Stump,LeafLitter,Granite,Limestone,Wheat,Pine,Apple,Grapevine,Ivy,BreadWheat,Barley,GardenPea,Daisy,Count
};
struct Planting {
  FloraKind kind;
  float x,z,scale;
  uint32_t seed;
  float sink=0;
};
struct Track {float x,z,toX,toZ,width;};
struct Landscape {
  Landscape(iso_engine*,iso_frame&,const std::function<void()>&,bool settlement=true);
  ~Landscape();
  void reset(std::span<const Track> tracks);
  void addTracks(std::span<const Track> tracks);
  // Handle identifies the first stem, which can be felled independently.
  void plant(int handle,std::span<const Planting> patch);
  void tilt(int handle,float angle,float heading);
  void flush();
 private:
  struct State;
  std::unique_ptr<State> state;
};
void field(iso_engine* engine, iso_frame& frame, const std::function<void()>& pump);
}  // namespace battle
