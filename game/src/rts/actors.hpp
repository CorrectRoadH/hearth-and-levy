#pragma once
#include "people/character.hpp"
#include "people/skin.hpp"
#include "world.hpp"
#include "hud.hpp"
#include <exception>

namespace battle::rts {
struct TownView;
constexpr V colours[]{{.018f,.112f,.31f},{.376f,.022f,.011f},{.03f,.235f,.125f},{.486f,.231f,.009f},
  {.197f,.06f,.12f},{.248f,.036f,.085f},{.128f,.045f,.17f},{.24f,.055f,.031f}};
// Told apart by players who confuse red with green or blue with yellow.
constexpr V distinctColours[]{{.006f,.135f,.36f},{.52f,.09f,.004f},{.62f,.53f,.045f},{.43f,.12f,.27f},
  {.08f,.35f,.62f},{.55f,.24f,.006f},{.006f,.24f,.12f},{.16f,.16f,.17f}};
static_assert(std::size(colours)==owners&&std::size(distinctColours)==owners);

// This renderer owns human poses and equipment only. Network simulation state
// and the layout of the settlement do not depend on the visible kit.
class Actors {
 public:
  Actors(const std::filesystem::path& directory,bool hardware,bool settlement=false);
  iso_crowd draw(const World&,int local,float alpha,const Screen&,std::span<const int> selection={},
                 const TownView* home=nullptr);
  void drawRower(const Object& person,Basis boat,float phase,bool rowing);
  static Basis skiffOar(int side,float phase,bool rowing);
  void reset();
  void perspective(Screen& screen,iso_frame& frame);
  void begin(){pieces.clear();poses.clear();skin.begin();}
  void submit(const people::Person& p,const people::Loadout& kit,const Motion& motion,
              Basis root,float time,int style,V colour){
    characters.compose(p,kit,motion,root,1,time,style,colour,poses.emplace_back(),pieces);
  }
  void flight(Basis launch,V end,float duration,float progress,float stature,bool tower=false);
  iso_crowd finish()const;
  unsigned samples=2;
  const V* dyes=colours;  // of the sides
 private:
  friend class Architecture;
  friend void drawSkiffs(Actors&,const World&,int,const Screen&,float);
  friend void drawRams(Actors&,const World&,int,const Screen&,float);
  friend void drawBridges(Actors&,const World&,int,const Screen&);
  Assets art;
  people::Characters characters;
  people::WristSkin skin;
  struct Rig {Motion u{};people::Person person{};int tick=-1;};
  std::vector<Rig> rigs;
  std::vector<iso_crowd_instance> poses;
  std::vector<iso_crowd_piece> pieces;
  struct Subject {size_t body=SIZE_MAX,first=0,hands=0,last=0;bool sheltered=false;} subject;
  std::vector<uint8_t> instanceMask,pieceMask;
  std::vector<uint8_t> selected;
  std::vector<int> controlled,visible;
  struct Batch {
    std::vector<iso_crowd_piece> parts;
    std::exception_ptr failure;
  };
  std::vector<Batch> batches;
  void add(uint32_t,Basis,V colour={1,1,1});
  void human(const World&,const Object&,float alpha,float time,Basis root,const Screen&,bool own,const Arms* drill,
             iso_crowd_instance& pose,std::vector<iso_crowd_piece>& parts);
  void effects(const World&,int local,float now,const Screen&);
};
} // namespace battle::rts
