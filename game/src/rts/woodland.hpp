#pragma once
#include "field.hpp"
#include "world.hpp"

namespace battle::rts {
// Only the game knows what grew at an economic resource position. The renderer
// consumes the same native species handles as the rest of the landscape.
class Woodland {
  struct Stand {int id;bool exhausted=false;};
  Landscape& land;
  const World* current=nullptr;
  std::vector<Stand> stands;
  int lastTick=-1;
  int fallen=0;
  void populate(const World&);
 public:
  explicit Woodland(Landscape& view):land(view){}
  void reset(){current=nullptr;}
  void update(const World&,float);
  int cleared()const{return fallen;}
};
} // namespace battle::rts
