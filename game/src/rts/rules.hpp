#pragma once

#include "battle.hpp"
#include "extent.hpp"
#include "people/apparel.hpp"
#include <string>
#include <string_view>

namespace battle::rts {

constexpr int players = 4, tickRate = 20, maxSelection = 200, queueLimit = 8;
// Bands have distinct turf, sight and hostility. They occupy no lobby seats.
constexpr int bandCount = 4, owners = players + bandCount;
constexpr bool bandit(int owner){return owner>=players&&owner<owners;}
// Winner IDs 0..3 are civic teams, 4 is a draw. Each independent band
// has a separate victory condition, including against its former allies.
constexpr int bandVictory(int player){return players+1+player;}
constexpr float tickSeconds = 1.f/tickRate;
constexpr int maxObjects=65000;
enum class Faction : uint8_t { Medieval, Rome, Greek, Barbarian, Count };
enum class Seat : uint8_t { Open, Human, Easy, Normal, Hard, Closed, Count };
constexpr int factionCount(Seat seat){
  return int(seat>=Seat::Easy&&seat<=Seat::Hard?Faction::Count:Faction::Barbarian);
}
// Roof, doorway and garden must use the same authored floor plan.
constexpr int architectureStyle(Faction faction){
  return faction==Faction::Barbarian?int(Faction::Medieval):int(faction);
}
enum class Map : uint8_t { Plains, Ridge, Crossroads, Frontier, Estuary, Count };
// Stock retains the four original skirmish slots. Town ore and equipment are
// physical goods. Neither is a currency or a legal index into Stock.
enum class Resource : uint8_t {
  Food, Wood, Stone, Gold, Ore, Sword, Wool, Cloth, Hide, Leather, Dye, Wheat, Barley, Peas,
  WarSpear, Bow, Shield, HideCoat, Gambeson, Mail, Plate, Fish, Stick, Pebble, Hat, Shirt, Legwear, Boots, Count
};
constexpr Resource weapons[]{Resource::Sword,Resource::WarSpear,Resource::Bow};
constexpr Resource protection[]{Resource::HideCoat,Resource::Gambeson,Resource::Mail,Resource::Plate};
constexpr Resource militaryGoods[]{Resource::Sword,Resource::WarSpear,Resource::Bow,Resource::Shield,
                                  Resource::HideCoat,Resource::Gambeson,Resource::Mail,Resource::Plate};
constexpr int stonePouch=6;
constexpr bool improvised(Resource g){return g==Resource::Stick||g==Resource::Pebble;}
constexpr bool weapon(Resource g){return g==Resource::Sword||g==Resource::WarSpear||g==Resource::Bow||improvised(g);}
constexpr bool protective(Resource g){return g>=Resource::HideCoat&&g<=Resource::Plate;}
constexpr bool armament(Resource g){return g==Resource::Sword||(g>=Resource::WarSpear&&g<=Resource::Plate);}
// Only the visible articles cross the fog boundary. Who paid for each of
// them is kept in the issuing settlement's private ledger.
struct Arms {
  Resource weapon=Resource::Count,coat=Resource::Count;
  bool shield=false;
  bool valid()const{
    return (weapon==Resource::Count||rts::weapon(weapon))&&
      (coat==Resource::Count||protective(coat))&&(!shield||weapon==Resource::Sword);
  }
  bool empty()const{return weapon==Resource::Count&&coat==Resource::Count&&!shield;}
  bool has(Resource item)const{
    return item!=Resource::Count&&(weapon==item||coat==item||(item==Resource::Shield&&shield));
  }
  bool operator==(const Arms&)const=default;
};
using Stock = std::array<int,4>;
enum class Kind : uint8_t {
  Worker, Guard, Spear, Bowman, Champion, Trader, Ram,
  Town, House, Farm, Depot, Barracks, Range, Market, Forge, Tower, Workshop, Wall,
  Tree, Berries, Rock, Ore, Post, Crag, Pasture, Weaver, Tannery, Tailor, Hall, Manor, Palisade, Gate, Camp, Armoury, Wharf, Count
};
enum class Tech : uint8_t { Town, Harvest, Saw, Masonry, Blades, Armour, Fletching, Caravan, Count };
enum class Task : uint8_t { Idle, Move, AttackMove, Patrol, Guard, Gather, Deposit, Build, Trade, Attack, Garrison, Tend, Sow };
enum class Verb : uint8_t { Go, AttackMove, Patrol, Hold, Stop, Target, Build, Train, Research, Cancel, Rally,
  Buy, Sell, Drop, Evacuate, Demolish, Surrender, Give, Formation, Project, Pledge, Assign, Release,
  Reserve, Charter, TimeOff, TradePolicy, Plan, CancelPlan, Offer, Withdraw, TakeOffer, Commission, ClearCommission,
  CropPlan, Allocate, SwapGarment, Household, WatchPlan, WallLine, TradeOffice, Possess, Direct, Relinquish, War, Errand, Leadership, Counter, FieldOrder, Justice, Relations, Fishery, Ordnance, Hero };
enum class HeroOrder : uint8_t { Leave, Camp, Recruit, Follow, Hold, Advance, Return, Hunt, Weapon, Club, Pouch, Count };
enum class Justice : uint8_t { Pardon, Restitution, Exile, Count };
enum class Relations : uint8_t { FreeTrade, Travel, Count };
enum class Fishery : uint8_t { Launch, Fish, Return, Resume, Count };
enum class Ordnance : uint8_t { Borrow, Return, Purchase, Commission, Household, Equip, Stow, Count };
// Each field order is one validated command for a whole selection. Attack
// names a visible enemy, whereas Advance takes a point under any fog.
enum class FieldOrder : uint8_t { Move, Advance, Attack, Hold, Patrol, Halt, Muster, Arm, Recall, Release, Count };
enum class FieldRole : uint8_t { None, Levy, Sword, Spear, Archer, Scout, Brawler, Club, Thrower, Count };
constexpr bool irregular(FieldRole role){return role>=FieldRole::Brawler&&role<FieldRole::Count;}
enum class CounterAction : uint8_t { Donate, Import, Export, Commission, ClearCommission, Rest, Leave, StandDown, Count };
enum class Formation : uint8_t { Line, Column, Square, Loose };
struct Slot {
  Seat seat=Seat::Open;
  Faction faction=Faction::Medieval;
  int team=0;
  std::string name;
  bool ready=false;
  bool hero=false;
  bool delegated() const {return hero||bot();}
  bool active() const {return seat>=Seat::Human && seat<=Seat::Hard;}
  bool bot() const {return seat>=Seat::Easy && seat<=Seat::Hard;}
  bool validFaction()const{return int(faction)<factionCount(seat);}
  bool raiders()const{return bot()&&faction==Faction::Barbarian;}
};
struct SkillRules {
  int total=8,perSkill=3,chance=35;
  bool valid()const{return total>0&&total<=40&&perSkill>0&&perSkill<=5&&chance>=0&&chance<=100;}
};
struct Settings {
  std::array<Slot,players> slots{{
    {Seat::Human,Faction::Medieval,0,"Player",true},
    {Seat::Normal,Faction::Rome,1,"",true},
    {Seat::Open,Faction::Greek,2,"",false},
    {Seat::Open,Faction::Medieval,3,"",false}
  }};
  Map map=Map::Plains;
  uint32_t seed=913;
  int limit=120;
  bool fog=true;
  bool rich=false;
  bool muster=false; // Frontier start with a trained watch in the field.
  SkillRules skills;
  bool valid() const;
  int count() const;
  // The public map layout supplies scouting routes. No owner, building
  // or information about occupancy is attached to a starting region.
  std::array<Point,players> startingRegions() const;
};
struct Spec {
  std::string_view name;
  Stock cost;
  int seconds,hp;
  float radius, speed=0, reach=0;
  int attack=0, armour=0, cooldown=0;
  std::string_view hint{};
};
struct Upgrade {
  std::string_view name;
  Kind site;
  Stock cost;
  int seconds;
  std::string_view description;
};
constexpr int kinds=int(Kind::Count), techs=int(Tech::Count);
const Spec& spec(Kind k);
const Upgrade& tech(Tech t);
// The same advance priced and explained for a town, where food means cooked
// meals and a full store holds tens of goods.
const Upgrade& research(Tech t);
constexpr bool needsCharter(Tech t){return t>=Tech::Masonry;}
constexpr bool teaches(Kind k){return k==Kind::Town||k==Kind::Farm||k==Kind::Forge||k==Kind::Range||k==Kind::Market;}
std::string_view name(Kind k,Faction f);
std::string_view name(Faction f);
std::string_view name(Seat s);
std::string_view name(Resource r);
std::string_view name(Task task);
std::string_view name(Map map);
std::string_view bonus(Faction f);
std::string_view objective(Map map);
bool needsCharter(Kind);
bool trains(Kind building,Kind unit);
constexpr bool mobile(Kind k){return k<=Kind::Ram;}
constexpr bool military(Kind k){return mobile(k) && k!=Kind::Worker && k!=Kind::Trader;}
constexpr bool barrier(Kind k){return k==Kind::Wall||k==Kind::Palisade;}
constexpr bool fortification(Kind k){return barrier(k)||k==Kind::Gate;}
constexpr bool building(Kind k){return (k>=Kind::Town&&k<=Kind::Wall)||(k>=Kind::Pasture&&k<=Kind::Wharf);}
constexpr bool civicBuilding(Kind k){return building(k)&&k!=Kind::Camp;}
constexpr int repairYield(Kind k){return fortification(k)?39:13;}
constexpr float siteGap(Kind a,Kind b,bool ai=false){
  if(fortification(a)&&fortification(b)&&(barrier(a)||barrier(b)))return -.19f;
  return ai?1.62f:.59f;
}
constexpr bool residence(Kind k){return k==Kind::House||k==Kind::Hall||k==Kind::Manor;}
constexpr int householdSize(Kind k){return k==Kind::Manor?6:k==Kind::Hall?5:k==Kind::House?4:0;}
constexpr int chestLimit(Kind k){return k==Kind::Manor?108:k==Kind::Hall?64:k==Kind::House?32:0;}
constexpr int fuelCost(Kind k){return k==Kind::Manor?3:k==Kind::Hall?2:k==Kind::House?1:0;}
constexpr bool crop(Resource g){return g>=Resource::Wheat&&g<=Resource::Peas;}
constexpr Resource crops[]{Resource::Wheat,Resource::Barley,Resource::Peas};
constexpr bool ingredient(Resource g){return crop(g)||g==Resource::Fish;}
constexpr Resource ingredients[]{Resource::Wheat,Resource::Barley,Resource::Peas,Resource::Fish};
constexpr bool resource(Kind k){return (k>=Kind::Tree && k<=Kind::Ore)||k==Kind::Farm;}
constexpr bool store(Kind k){return k==Kind::Town||k==Kind::Depot;}
constexpr int population(Kind k){return k==Kind::Ram?3:k==Kind::Champion?2:mobile(k)?1:0;}
constexpr int beds(Kind k){return k==Kind::Town?16:k==Kind::House?10:k==Kind::Hall?12:k==Kind::Manor?14:0;}
constexpr int garrisonLimit(Kind k){return k==Kind::Town?10:k==Kind::Tower?4:0;}
constexpr Resource yields(Kind k){
  return k==Kind::Tree?Resource::Wood:k==Kind::Rock?Resource::Stone:k==Kind::Ore?Resource::Gold:Resource::Food;
}
constexpr float sq(float v){return v*v;}
inline float distance(Point a,Point b){return std::sqrt((a-b).sq());}
inline float dot(Point a, Point b){return a.x*b.x+a.z*b.z;}
inline Point right(Point p){return {p.z,-p.x};}
inline Point clampToMap(Point p,float margin=0){
  return {std::clamp(p.x,margin-edge,edge-margin),std::clamp(p.z,margin-edge,edge-margin)};
}
std::string price(const Stock& cost); // "40 stone and 25 coins"
// "1 coin", "2 coins" or, with a plural of its own, "3 children".
std::string several(int64_t n,std::string_view one,std::string_view many={});
} // namespace battle::rts
