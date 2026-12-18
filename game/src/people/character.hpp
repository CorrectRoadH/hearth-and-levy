#pragma once
#include "clothing.hpp"
#include "weapons.hpp"

namespace battle::people {
// Game logic chooses a loadout. Neither the rig nor the equipment library
// depends on a job, a civilisation, a player slot or a simulation tick.
struct Loadout {
  Clothing clothes;
  Equipment gear;
  Action action=Action::Ready;
  Grip grip()const{return gear.grip(action);}
};

class Characters {
 public:
  explicit Characters(const Assets& assets):models(assets),wardrobe(assets),armoury(assets){}
  void compose(const Person& person,const Loadout& look,const Motion& motion,Basis root,
      float alpha,float time,int style,V colour,iso_crowd_instance& result,
      std::vector<iso_crowd_piece>& pieces)const;
 private:
  Models models;
  Wardrobe wardrobe;
  Armoury armoury;
};

// Same original variations as a normal soldier, without any accessory
// allocations. The large battle can still batch thousands of armoured troops.
void dressInfantry(iso_crowd_instance& pose,int id);
} // namespace battle::people
