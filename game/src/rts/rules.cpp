#include "rules.hpp"
#include <array>
#include <format>

namespace battle::rts {
namespace {
using enum Kind;
// Costs are ordered food, wood, stone, gold. Attack recovery is in simulation ticks.
constexpr Spec catalogue[]{
 {"Worker",{50,0,0,0},12,58,.32f,3.55f,1.1f,5,0,26,"Gathers resources, builds and repairs."},
 {"Swordsman",{55,0,0,15},12,124,.39f,3.91f,1.38f,17,3,17,"Shield infantry. Effective against archers."},
 {"Spearman",{40,22,0,0},11,93,.39f,3.67f,2.23f,15,1,21,"Long reach. Bonus damage against elite troops."},
 {"Archer",{35,42,0,12},14,73,.34f,3.84f,12.6f,12,0,31,"Ranged support. Effective against spearmen."},
 {"Champion",{85,0,0,52},22,206,.42f,4.12f,1.54f,26,5,18,"Elite assault infantry. Uses two population."},
 {"Trader",{0,80,0,20},17,98,.51f,4.28f,0,0,1,0,"Carries gold between a market and a trade post."},
 {"Battering ram",{0,130,0,70},28,385,.82f,2.42f,1.8f,78,9,38,"Breaks buildings. Needs an escort and three population."},
 {"Town centre",{0,300,195,0},48,1600,4.2f,0,15,16,4,26,"Trains workers, stores resources and shelters ten units."},
 {"House",{0,55,0,0},12,330,2.05f,0,0,0,1,0,"Provides ten population."},
 {"Farm",{0,55,0,0},10,240,2.43f,0,0,0,0,0,"Assign workers for a renewable source of food."},
 {"Storehouse",{0,85,0,0},16,450,2.25f,0,0,0,1,0,"A drop-off point for all resources. Research gathering."},
 {"Barracks",{0,135,20,0},22,750,2.92f,0,0,0,2,0,"Trains infantry and elite troops."},
 {"Archery range",{0,145,0,0},21,580,2.81f,0,0,0,2,0,"Trains archers and improves their range."},
 {"Market",{0,145,25,0},24,620,2.92f,0,0,0,1,0,"Trade goods for gold and commission caravans."},
 {"Blacksmith",{0,130,70,0},25,670,2.55f,0,0,0,2,0,"Upgrade the army's weapons and armour."},
 {"Watchtower",{0,65,90,0},21,760,1.57f,0,17,21,4,27,"Fires arrows and shelters four. Garrison for more damage."},
 {"Siege workshop",{0,170,80,0},32,850,3.12f,0,0,0,3,0,"Builds battering rams for sieges."},
 {"Stone wall",{0,0,12,0},4,475,.96f,0,0,0,5,0,"Strong cover against infantry and arrows. Leave two sections for a gate."},
 {"Woodland",{},0,1,1.03f},{"Berry bushes",{},0,1,1.35f},{"Stone outcrop",{},0,1,1.67f},
 {"Gold vein",{},0,1,1.65f},{"Trading post",{},0,1,3.36f},{"High ground",{},0,1,3.27f},
 {"Sheep pasture",{0,56,0,0},13,290,3.15f,0,0,0,1,0,"Feeds the founding flock. Shepherds shear grown sheep."},
 {"Weaving house",{0,68,10,0},16,390,2.32f,0,0,0,1,0,"Weavers spin and weave wool into cloth, or prepare dyes."},
 {"Tannery",{0,55,12,0},15,360,2.32f,0,0,0,1,0,"Tanners cure hides into leather using bark."},
 {"Tailor",{0,64,8,0},16,410,2.26f,0,0,0,1,0,"Fills household orders for garments, hats and boots."},
 {"Hall house",{0,88,18,0},19,490,2.54f,0,0,0,2,0,"A five-person home with room for 64 goods."},
 {"Manor",{0,138,64,0},29,780,3.26f,0,0,0,3,0,"A large six-person home with a private store of 108 goods."},
 {"Palisade",{0,4,0,0},2,156,.96f,0,0,0,1,0,"Quick timber cover. Drag a line and leave two sections for a gate."},
 {"Timber gate",{0,16,0,0},8,312,1.84f,0,0,0,2,0,"Lets traffic through in peace. Closes under threat once the entrance is clear."},
 {"Outlaw camp",{0,4,0,0},8,210,2.75f,0,0,0,0,0,"Outlaws return here with stolen supplies."},
 {"Armoury",{0,82,28,0},16,480,2.38f,0,0,0,2,0,"Lend weapons, armour and shields to residents."},
 {"Fishing wharf",{0,72,12,0},14,350,2.21f,0,0,0,1,0,"Build a skiff and bring fish ashore."}
};
static_assert(std::size(catalogue)==kinds);
constexpr Upgrade advances[]{
 {"Town charter",Town,{220,0,70,85},35,"Unlocks elite troops, advanced research and siege works."},
 {"Crop rotation",Depot,{75,75,0,0},22,"Food is gathered 40% faster."},
 {"Frame saw",Depot,{75,0,0,45},22,"Gather wood 40% faster and carry six extra goods."},
 {"Masonry",Town,{100,0,90,45},27,"Buildings take four less damage per hit."},
 {"Tempered steel",Forge,{140,0,0,115},27,"Melee infantry gain four attack."},
 {"Reinforced mail",Forge,{120,0,0,125},32,"Infantry and archers gain two armour."},
 {"Fletching",Range,{0,135,0,85},26,"Archers gain three damage and two range."},
 {"Merchant guild",Market,{125,125,0,60},28,"Caravans return 50% more gold."}
};
static_assert(std::size(advances)==techs);
constexpr Upgrade lessons[]{
 {"Town charter",Town,{0,0,40,40},60,"Opens five crafts and wins 6 trust."},
 {"Crop rotation",Farm,{0,30,0,20},45,"Fields and berries are gathered 40% faster."},
 {"Frame saw",Town,{0,40,0,20},45,"Trees are felled 40% faster."},
 {"Masonry",Town,{0,0,70,25},60,"Buildings take 4 less damage per hit."},
 {"Tempered steel",Forge,{0,40,0,45},60,"Swords and spears strike 4 harder."},
 {"Reinforced mail",Forge,{0,30,0,50},75,"Soldiers in a coat gain 2 armour."},
 {"Fletching",Range,{0,55,0,30},60,"Bows gain 3 damage and 2 m of range."},
 {"Merchant guild",Market,{0,35,0,50},60,"Carts carry half as much again."}
};
static_assert(std::size(lessons)==techs);
using namespace std::literals;
}
const Spec& spec(Kind k){return catalogue[int(k)];}
const Upgrade& tech(Tech t){return advances[int(t)];}
const Upgrade& research(Tech t){return lessons[int(t)];}
std::string_view name(Faction f){return std::array{"Medieval"sv,"Rome"sv,"Greek"sv,"Barbarian"sv}[int(f)];}
std::string_view name(Kind k,Faction f){
  switch(k){
    case Guard:return std::array{"Man-at-arms"sv,"Legionary"sv,"Swordsman"sv,"Raider"sv}[int(f)];
    case Champion:return std::array{"Knight"sv,"Praetorian"sv,"Royal guard"sv,"Chieftain"sv}[int(f)];
    case Spear:return std::array{"Pikeman"sv,"Triarius"sv,"Hoplite"sv,"Spearman"sv}[int(f)];
    case Bowman:return std::array{"Longbowman"sv,"Sagittarius"sv,"Archer"sv,"Hunter"sv}[int(f)];
    case Town:return std::array{"Keep"sv,"Forum"sv,"Acropolis"sv,"Stronghold"sv}[int(f)];
    default:return spec(k).name;
  }
}
std::string_view bonus(Faction f){
  return std::array{"Archers shoot 2 m farther. Farms yield 25% more."sv,
   "Legionaries gain 2 armour. Construction is 20% faster."sv,
   "Hoplites resist arrows and hit harder. Trade gains 30%."sv,
   "Woodcutters work 20% faster. Favours raiders and timber defences."sv}[int(f)];
}
std::string_view name(Seat s){return std::array{"Open"sv,"Human"sv,"Easy AI"sv,"Normal AI"sv,"Hard AI"sv,"Closed"sv}[int(s)];}
std::string_view name(Resource r){return std::array{"Food"sv,"Wood"sv,"Stone"sv,"Gold"sv,"Ore"sv,"Sword"sv,
 "Wool"sv,"Cloth"sv,"Hide"sv,"Leather"sv,"Dye"sv,"Wheat"sv,"Barley"sv,"Peas"sv,"Spear"sv,"Bow"sv,"Shield"sv,"Hide coat"sv,"Gambeson"sv,"Mail"sv,"Plate"sv,"Fish"sv,"Wooden club"sv,"Throwing stone"sv,
 "Hat"sv,"Shirt"sv,"Legwear"sv,"Boots"sv}[int(r)];}
std::string_view name(Task task){return std::array{"Idle"sv,"Moving"sv,"Advancing"sv,"Patrolling"sv,"Holding"sv,
 "Gathering"sv,"Returning goods"sv,"Building"sv,"Trading"sv,"Attacking"sv,"Taking shelter"sv,"Shearing"sv,"Sowing"sv}[int(task)];}
std::string_view name(Map map){return std::array{"Plains"sv,"Ridge"sv,"Crossroads"sv,"Frontier"sv,"Estuary"sv}[int(map)];}
std::string_view objective(Map map){
  return std::array{"Open grasslands along the trade roads."sv,"Rocky passes guard the richest veins."sv,
   "Trade routes meet around a wooded centre."sv,
   "Established towns compete over scarce timber and ore."sv,
   "Settle the coast, fish the river and hold the bridges."sv}[int(map)];
}
bool needsCharter(Kind k){return k==Champion||k==Workshop||k==Ram;}
bool trains(Kind b,Kind u){
  return (b==Town && u==Worker)||(b==Barracks && (u==Guard||u==Spear||u==Champion))||
    (b==Range && u==Bowman)||(b==Market && u==Trader)||(b==Workshop && u==Ram);
}
std::string several(int64_t n,std::string_view one,std::string_view many){
  return n==1?std::format("1 {}",one):many.empty()?std::format("{} {}s",n,one):std::format("{} {}",n,many);
}
std::string price(const Stock& cost){
  std::string result;
  int left=int(std::ranges::count_if(cost,[](int n){return n!=0;}));
  for(int i=0;i<4;i++) if(cost[i]){
    if(!result.empty()) result+=left==1?" and ":", ";
    result+=i==3?several(cost[i],"coin"):std::format("{} {}",cost[i],std::array{"food","wood","stone"}[i]);
    --left;
  }
  return result;
}
int Settings::count() const {return int(std::ranges::count_if(slots,&Slot::active));}
bool Settings::valid()const{
  if((muster&&map!=Map::Frontier)||!skills.valid()||map>=Map::Count||(limit!=80 && limit!=120 && limit!=200)||slots[0].seat!=Seat::Human)return false;
  bool rival=false;
  for(auto& seat:slots){
    if((seat.hero&&seat.seat!=Seat::Human)||seat.seat>=Seat::Count||!seat.validFaction()||seat.team<0||seat.team>=players||seat.name.size()>18)return false;
    if(seat.active() && seat.team!=slots[0].team)rival=true;
  }
  return rival;
}
} // namespace battle::rts
