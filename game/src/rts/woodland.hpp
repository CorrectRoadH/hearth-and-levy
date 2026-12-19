#pragma once
#include "field.hpp"
#include "world.hpp"
#include <unordered_map>

namespace battle::rts {
// Only the game knows what grew at an economic resource position. The renderer
// consumes the same native species handles as the rest of the landscape.
class Woodland {
  struct Stand {int id;bool exhausted=false;int cut=-1;};
  Landscape& land;
  const World* current=nullptr;
  std::vector<Stand> stands;
  std::vector<uint8_t> known,clearedSites;
  void roads(const World&,std::vector<Track>&);
  std::unordered_map<int,int> gardens;
  void cultivated(const World&,bool);
  int local=-1;
  int lastTick=-1;
  int fallen=0;
  void populate(const World&);
 public:
  explicit Woodland(Landscape& view):land(view){}
  void reset(){current=nullptr;}
  void update(const World&,float,int localPlayer=-1);
  int cleared()const{return fallen;}
};
} // namespace battle::rts
