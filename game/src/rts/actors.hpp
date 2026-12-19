#pragma once
#include "people/character.hpp"
#include "people/skin.hpp"
#include "world.hpp"
#include "hud.hpp"
#include <exception>

namespace battle::rts {
constexpr V colours[]{{.018f,.112f,.31f},{.376f,.022f,.011f},{.03f,.235f,.125f},{.486f,.231f,.009f}};

// This renderer owns human poses and equipment only. Network simulation state
// and the layout of the settlement do not depend on the visible kit.
class Actors {
 public:
  Actors(const std::filesystem::path& directory,bool hardware,bool settlement=false);
  iso_crowd draw(const World&,int local,float alpha,const Screen&,std::span<const int> selection={});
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
 private:
  friend class Architecture;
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
  void human(const World&,const Object&,float alpha,float time,Basis root,const Screen&,bool own,
             iso_crowd_instance& pose,std::vector<iso_crowd_piece>& parts);
  void effects(const World&,int local,float now,const Screen&);
};
} // namespace battle::rts
