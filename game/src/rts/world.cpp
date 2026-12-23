#include "world.hpp"
#include "town/community.hpp"
#include "town/layout.hpp"
#include <bit>
#include <stdexcept>

namespace battle::rts {
using enum Kind;

void Vision::reveal(Point p,float radius){
  int c=cell(p), reach=int(radius*.5f)+1;
  for(int j=std::max(0,c/side-reach);j<=std::min(side-1,c/side+reach);j++){
    float dz=2*j+1-edge-p.z;
    float width=radius*radius-dz*dz;
    if(width<0)continue;
    float extent=std::sqrt(width);
    int left=std::max(0,int((p.x+edge-extent)*.5f)),rightEdge=std::min(side-1,int((p.x+edge+extent)*.5f));
    if(left>rightEdge)continue;
    const int from=j*side+left,to=j*side+rightEdge+1;
    tiles.touch(from,to);
    std::fill(tiles.cells.begin()+from,tiles.cells.begin()+to,uint8_t(2));
  }
}
void Vision::remember(){
  auto* cells=tiles.cells.data();
  for(size_t i=tiles.first;i<tiles.last;++i)cells[i]=std::min(cells[i],uint8_t(1));
}
void Vision::share(Vision& other){
  auto& ally=other.tiles;
  tiles.touch(ally.first,ally.last);
  ally.touch(tiles.first,tiles.last);
  auto* a=tiles.cells.data();
  auto* b=ally.cells.data();
  for(size_t i=tiles.first;i<tiles.last;++i)a[i]=b[i]=std::max(a[i],b[i]);
}
void World::vision(){
  // Disabling player fog does not give outlaws a map of every caravan.
  for(int i=0;i<owners;++i){
    if(!config.fog&&i<players)sight[i].tiles.fill(2);
    else sight[i].remember();
  }
  const int hour=Community::hour(tick);
  const bool night=managed&&(hour>=21||hour<6);
  auto reveal=[&](int id){
    auto& u=objects[id];
    if(!u.active()||u.owner<0||(!config.fog&&u.owner<players))return;
    float radius=u.kind==Tower?25.f:u.kind==Town?24.f:building(u.kind)?12.f:
      u.levy&&u.recon?21.f:u.kind==Bowman?18.f:military(u.kind)?15.f:12.f;
    if(night)radius*=u.kind==Tower?.84f:.65f;
    sight[u.owner].reveal(u.p,radius);
  };
  for(auto& craft:boats)if(craft.afloat())sight[craft.owner].reveal(craft.p,night?8.f:14.f);
  for(int id:actors)reveal(id);
  for(int id:structures)reveal(id);
  if(!config.fog)return;
  for(int i=0;i<players;i++)for(int j=i+1;j<players;j++)
    if(allied(i,j))sight[i].share(sight[j]);
}
bool World::visible(int player,const Object& o)const{
  if(o.inside||o.afloat||player>=owners)return false;
  if(finished()||(!config.fog&&!bandit(player))||player<0||allied(player,o.owner)||o.kind==Post||o.kind==Crag)return true;
  return sight[player].at(o.p)>=(o.owner<0?1:2);
}
World::World(Settings settings,Layout layout):config(std::move(settings)){
  if(!config.valid())throw std::invalid_argument("Select at least two opposing teams.");
  if(layout)layout(*this);else generate();
  if(managed&&(config.fog||std::ranges::any_of(config.slots,&Slot::hero)))for(int id:sources){
    const auto& o=objects[id];
    if(o.kind==Kind::Tree)canopy.push_back({id,o.p,o.amount<=24});
  }
  rebuild();vision();
}
int World::spawn(Kind k,int owner,Point p,bool finished){
  if(objects.size()>=maxObjects||k>=Kind::Count||owner < -1||owner>=owners)return 0;
  if((building(k)||mobile(k))&&owner<0)return 0;
  // Exiles change allegiance in person. A camp is their only foundation.
  if((k==Camp)!=bandit(owner))return 0;
  int id=int(objects.size());
  Object& o=objects.emplace_back();
  o.id=id; o.kind=k;o.owner=owner;o.p=o.prev=o.anchor=clampToMap(p,spec(k).radius+.1f);
  o.hp=o.maxHp=spec(k).hp+(k==Spear && faction(owner)==Faction::Greek?18:0);
  o.built=finished?spec(k).seconds*tickRate*100:0;
  if(!finished)o.hp=std::max(1,o.hp/9);
  o.angle=o.lastAngle=building(k)?0.f:owner>=0?(o.p.x<0?pi*.5f:-pi*.5f):random(id+config.seed)*2*pi;
  o.stride.phase=random(id+config.seed);
  o.lastStride=o.stride;
  if(mobile(k)){
    o.appearance=config.seed+id;
    if(managed&&military(k)&&k!=Ram)
      while(!people::canWearArmour(people::bodyFor(o.appearance)))o.appearance+=65537u;
    // An explicitly placed company arrives with its own weapons. A town's
    // ordinary recruits start as workers and draw stock in finishStation.
    if(k==Guard||k==Champion)o.arms.weapon=Resource::Sword;
    else if(k==Spear)o.arms.weapon=Resource::WarSpear;
    else if(k==Bowman)o.arms.weapon=Resource::Bow;
    for(auto& style:o.outfit.worn)style.fit=people::bodyFor(o.appearance);
    actors.push_back(id);
    // A managed ram carries three existing residents.
    if(!managed||k!=Ram)sides[owner].population+=population(k);
  }else{
    changed=true;
    if(building(k)){
      if(managed&&residence(k)){
        // The host chooses a floor plan once. Adjacent founding houses
        // alternate through all three before repeating, independent of visibility.
        int n=0;
        for(int other:structures)if(objects[other].owner==owner&&objects[other].kind==k)++n;
        auto h=hash(config.seed+uint32_t(owner)*2657u+uint32_t(k)*117u);
        o.housePlan=uint8_t((h%3+n*(1+(h>>5)%2))%3);
      }
      structures.push_back(id);
      if(finished)sides[owner].capacity+=beds(k);
    }else sources.push_back(id);
    if(k==Farm&&!managed)o.amount=1000;
    if(k==Tree)o.amount=185;
    if(k==Berries)o.amount=420;
    if(k==Rock)o.amount=1200;
    if(k==Ore)o.amount=950;
  }
  return id;
}
std::array<Point,players> Settings::startingRegions() const {
  if(map==Map::Estuary){
    if(count()==2)return {{{-64,66},{64,66}}};
    return {{{-64,-106},{64,-106},{-64,66},{64,66}}};
  }
  // Frontier is the contested valley. New foundations have room for
  // farms, outworks and satellite settlements before meeting a rival.
  const float x=map==Map::Frontier?80.f:104.f;
  switch (count()) {
  case 2: return {{{-x,0},{x,0}}};
  case 3: return {{{-x,-x*.625f},{x,-x*.625f},{0,x*1.125f}}};
  default: return {{{-x,-x},{x,-x},{-x,x},{x,x}}};
  }
}
void World::generate(){
  settlementRoads=managed;
  const auto origins=config.startingRegions();
  int index=0;
  for(int i=0;i<players;i++){
    auto& side=sides[i];
    auto& slot=config.slots[i];
    if(!slot.active()){side.defeated=0;continue;}
    if(slot.name.empty())slot.name=std::string(name(slot.faction));
    side.stock=config.rich?Stock{900,1100,650,500}:Stock{325,375,170,120};
    side.automated=slot.bot();
    side.nextWave=(slot.seat==Seat::Hard?95:slot.seat==Seat::Easy?225:147)*tickRate;
    // Teams start on the same flank in the usual 1+3 vs 2+4 arrangement.
    const Point p=side.capital=origins[index++];
    const Point x={p.x>0?-1.f:1.f,0},z={0,p.z>0?-1.f:1.f};
    auto at=[&](float a,float b){return p+x*a+z*b;};
    if(managed){
      side.automated=false;
      if(config.map==Map::Frontier){frontier(i);continue;}
      side.stock={95,325,185,180};
      // Founders arrive with supplies for the hall and two cottages.
      foundingCamp(*this,i);
      continue;
    }
    side.base=spawn(Town,i,p);
    spawn(House,i,at(-7,2));
    spawn(Barracks,i,at(7,-5));
    spawn(Farm,i,at(-5,-6));
    spawn(Depot,i,at(5,8));
    int berry=spawn(Berries,-1,at(-2,7.5f));
    spawn(Berries,-1,at(-5,8.7f));
    int stone=spawn(Rock,-1,at(-13,4));
    int gold=spawn(Ore,-1,at(12,4));
    spawn(Ore,-1,at(15,6.5f));
    int oak=int(objects.size());
    for(int col=0;col<5;col++)for(int row=0;row<3;row++){
      int n=col*3+row;
      spawn(Tree,-1,at(2.7f+2.68f*col+.56f*random(n+35),13.f+2.64f*row+random(n+85)*.61f));
    }
    std::array<int,8> goals{berry,berry,oak,oak+3,oak+6,stone,gold,0};
    for(int n=0;n<int(goals.size());n++){
      auto& worker=objects[spawn(Worker,i,at(-3.4f+n,.48f*steady::sin(float(n))+5.21f))];
      if(goals[n])issue(worker,{Task::Gather,goals[n]});
    }
    for(int n=0;n<5;n++){
      auto& soldier=objects[spawn(n==4?Bowman:n%2?Spear:Guard,i,at(8.5f+(n%2)*1.5f,n*1.13f-1.05f))];
      soldier.angle=soldier.lastAngle=steady::atan2(-p.x,-p.z);
    }
  }
  hinterland(*this);
}
void World::rebuild(){
  space.reset(objects.size(),changed);
  for(int id:actors)if(objects[id].active())space.add(id,objects[id].p,objects[id].radius());
  for(int id:structures)if(valid(id))space.add(id,objects[id].p,objects[id].radius());
  if(!changed)return;
  nav.rebuild(config.map);
  hasWalls=false;
  for(auto& o:objects)if(o.id&&!mobile(o.kind)&&o.alive()){
    if((o.kind==Pasture||(managed&&o.kind==Farm))&&o.complete())continue;
    if(managed&&fortification(o.kind)&&!o.raisedWall()){
      if(o.gateOpen()&&o.progress()>.41f){
        // Keep an open centre for carts. The uprights and folded leaves
        // still occupy space along the edges of the approach.
        hasWalls=true;
        Point face{steady::sin(o.angle),steady::cos(o.angle)};
        for(float side:{-1.f,1.f}){
          auto hinge=o.p+right(face)*(side*Object::hinge);
          for(int i=0;i<3;++i)nav.obstacle(hinge-face*(.78f*i),.27f);
        }
      }
      continue;
    }
    if(!building(o.kind))space.addTerrain(o.id,o.p);
    hasWalls|=fortification(o.kind);
    nav.obstacle(o.p,o.kind==Kind::Tree?.39f:o.radius());
  }
  if(settlementRoads)connectStreets();
  changed=false;
}
int World::count(int player,Kind k,bool ready)const{
  const auto& group=mobile(k)?actors:structures;
  return int(std::ranges::count_if(group,[&](int id){
    const auto& o=objects[id];return o.owner==player && o.kind==k && o.alive() && (!ready||o.complete());
  }));
}
int World::nearest(int owner,Point p,Kind k,int skip)const{
  float best=1e9f;
  int result=0;
  auto& list=mobile(k)?actors:building(k)?structures:sources;
  for(int id:list){
    const auto& o=objects[id];
    if(id==skip||o.kind!=k||o.owner!=owner||!o.active()||!o.complete())continue;
    float d=(o.p-p).sq();
    if(d<best){best=d;result=id;}
  }
  return result;
}
int World::nearestStore(int owner,Point p)const{
  int a=nearest(owner,p,Town),b=nearest(owner,p,Depot);
  if(!a)return b;
  if(!b)return a;
  return distance(objects[a].p,p)-objects[a].radius()<distance(objects[b].p,p)-objects[b].radius()?a:b;
}
void World::notify(int player,std::string text,Point p){
  news.push_back({tick,player,p,std::move(text)});
  if(news.size()>40)news.pop_front();
  ++told;
}
void World::effect(Effect::Type type,const Object& o,int amount,Point dir){
  effects.push_back({type,o.p,dir,tick,o.owner,amount,hash(config.seed+tick*71u+o.id)});
}
void World::disconnect(int player){
  if(player<=0||player>=players||sides[player].defeated>=0)return;
  if(!managed)sides[player].automated=true;
  notify(-1,config.slots[player].name+" left. AI has taken command.",sides[player].capital);
}
} // namespace battle::rts
