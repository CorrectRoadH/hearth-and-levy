#pragma once

#include "battle.hpp"
#include <string>
#include <string_view>

namespace battle::rts {

constexpr int players = 4, tickRate = 20, maxSelection = 200, queueLimit = 8;
constexpr float tickSeconds = 1.f/tickRate, edge = 80.f;
constexpr int maxObjects=65000;
enum class Faction : uint8_t { Medieval, Rome, Greek, Count };
enum class Seat : uint8_t { Open, Human, Easy, Normal, Hard, Closed, Count };
enum class Map : uint8_t { Plains, Ridge, Crossroads, Count };
enum class Resource : uint8_t { Food, Wood, Stone, Gold, Count };
using Stock = std::array<int,4>;
enum class Kind : uint8_t {
  Worker, Guard, Spear, Bowman, Champion, Trader, Ram,
  Town, House, Farm, Depot, Barracks, Range, Market, Forge, Tower, Workshop, Wall,
  Tree, Berries, Rock, Ore, Post, Crag, Count
};
enum class Tech : uint8_t { Town, Harvest, Saw, Masonry, Blades, Armour, Fletching, Caravan, Count };
enum class Task : uint8_t { Idle, Move, AttackMove, Patrol, Guard, Gather, Deposit, Build, Trade, Attack, Garrison };
enum class Verb : uint8_t { Go, AttackMove, Patrol, Hold, Stop, Target, Build, Train, Research, Cancel, Rally,
  Buy, Sell, Drop, Evacuate, Demolish, Surrender, Give, Formation, Project, Pledge, Assign, Release };
enum class Formation : uint8_t { Line, Column, Square, Loose };
struct Slot {
  Seat seat=Seat::Open;
  Faction faction=Faction::Medieval;
  int team=0;
  std::string name;
  bool ready=false;
  bool active() const {return seat>=Seat::Human && seat<=Seat::Hard;}
  bool bot() const {return seat>=Seat::Easy && seat<=Seat::Hard;}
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
  bool valid() const;
  int count() const;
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
constexpr bool building(Kind k){return k>=Kind::Town && k<=Kind::Wall;}
constexpr bool resource(Kind k){return (k>=Kind::Tree && k<=Kind::Ore)||k==Kind::Farm;}
constexpr bool store(Kind k){return k==Kind::Town||k==Kind::Depot;}
constexpr int population(Kind k){return k==Kind::Ram?3:k==Kind::Champion?2:mobile(k)?1:0;}
constexpr int beds(Kind k){return k==Kind::Town?16:k==Kind::House?10:0;}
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
std::string price(const Stock& cost);
} // namespace battle::rts
