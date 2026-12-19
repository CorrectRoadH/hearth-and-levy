#pragma once
#include "motion.hpp"
#include <string_view>

namespace battle::people {
// Fit stays with the item, including in storage and in transit. The cut
// index is local to its catalogue and is never converted on an exchange.
enum class Body : uint8_t { Male, Female };
enum class Slot : uint8_t { Hat, Shirt, Legs, Boots, Count };
enum class Quality : uint8_t { Plain, Sturdy, Fine, Count };
enum class Pattern : uint8_t { Solid, Stripes, Checks, Embroidery, Count };
enum class Dye : uint8_t { Flax, Madder, Woad, Sage, Ochre, Plum, Umber, Count };
constexpr int garmentCount=int(Slot::Count),cutCount=3;
inline bool femaleBody(uint32_t seed){return random(seed+713)>=.5f;}
inline Body bodyFor(uint32_t seed){return femaleBody(seed)?Body::Female:Body::Male;}
inline float statureFor(Body body){return body==Body::Male?1.f:.947f;}
inline float bodyScale(uint32_t seed){return (.924f+.147f*random(seed))*statureFor(bodyFor(seed));}
// Settlement enlistment rules are independent of who may own an item.
constexpr bool canWearArmour(Body body){return body==Body::Male;}
constexpr bool canUseTwoHandedWeapon(Body body){return body==Body::Male;}
struct Style {
  Quality tier=Quality::Plain;
  Pattern pattern=Pattern::Solid;
  Dye dye=Dye::Flax;
  uint8_t cut=0;
  Body fit=Body::Male;
  bool valid()const{return fit<=Body::Female&&tier<Quality::Count&&pattern<Pattern::Count&&dye<Dye::Count&&cut<cutCount;}
  bool fits(Body body)const{return valid()&&body==fit;}
  bool operator==(const Style&)const=default;
};
struct Outfit {
  std::array<Style,garmentCount> worn{};
  Style& operator[](Slot slot){return worn[int(slot)];}
  const Style& operator[](Slot slot)const{return worn[int(slot)];}
  bool fits(Body body)const{
    return std::ranges::all_of(worn,[body](Style s){return s.fits(body);});
  }
  bool operator==(const Outfit&)const=default;
};
inline std::string_view name(Slot s){
  return std::array{"Hat","Shirt","Legwear","Boots"}[int(s)];
}
inline std::string_view name(Quality q){return std::array{"Plain","Sturdy","Fine"}[int(q)];}
inline std::string_view name(Pattern p){return std::array{"Solid","Stripes","Checks","Embroidery"}[int(p)];}
inline std::string_view name(Dye d){return std::array{"Flax","Madder","Woad","Sage","Ochre","Plum","Umber"}[int(d)];}
inline std::string_view name(Body b){return b==Body::Male?"Men's":"Women's";}
inline std::string_view cutName(Slot slot,Style style){
  constexpr const char* labels[2][garmentCount][cutCount]{
    {{"Field hat","Felt cap","Bycocket"},{"Tunic","Doublet","Jerkin"},
     {"Hose","Breeches","Trousers"},{"Turnshoes","Laced boots","Riding boots"}},
    {{"Sun hat","Linen cap","Kerchief"},{"Smock","Blouse","Kirtle"},
     {"Work skirt","Overskirt","Full skirt"},{"Strap shoes","Ankle boots","High boots"}}};
  return labels[int(style.fit)][int(slot)][style.cut];
}
} // namespace battle::people
