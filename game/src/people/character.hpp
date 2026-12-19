#pragma once
#include "clothing.hpp"
#include "view_arms.hpp"
#include "weapons.hpp"

namespace battle::people {
// Game logic chooses a loadout. Neither the rig nor the equipment library
// depends on a job, a civilisation, a player slot or a simulation tick.
struct Loadout {
  Clothing clothes;
  Equipment gear;
  Action action=Action::Ready;
  Loadout permitted(Body)const;
  Grip grip()const{return gear.grip(action);}
  float burden()const{
    switch(grip()){
      case Grip::Carry:return .21f;
      case Grip::Timber:return .61f;
      case Grip::Stone:return .82f;
      case Grip::Ore:return 1.f;
      case Grip::Cart:return .48f;
      case Grip::Pick:return .19f;
      case Grip::Tool:return .13f;
      case Grip::Mallet:return .06f;
      default:return 0;
    }
  }
};

class Characters {
 public:
  explicit Characters(const Assets&);
  void compose(const Person& person,const Loadout& look,const Motion& motion,Basis root,
      float alpha,float time,int style,V colour,iso_crowd_instance& result,
      std::vector<iso_crowd_piece>& pieces,const ViewArms* view=nullptr,
      const struct Rowing* rowing=nullptr,const iso_crowd_instance* articulated=nullptr)const;
 private:
  Models models;
  Wardrobe wardrobe;
  Armoury armoury;
  uint32_t grasp[3]{};
  uint32_t vambrace=0,forearm=0,nock=0;
};

// Same original variations as a normal soldier, without any accessory
// allocations. The large battle can still batch thousands of armoured troops.
void dressInfantry(iso_crowd_instance& pose,int id);
} // namespace battle::people
