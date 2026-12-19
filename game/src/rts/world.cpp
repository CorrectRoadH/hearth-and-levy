#include "world.hpp"
#include "town/community.hpp"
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
    std::fill(tiles.begin()+j*side+left,tiles.begin()+j*side+rightEdge+1,uint8_t(2));
  }
}
void World::vision(){
  for(auto& view:sight)
    for(auto& tile:view.tiles)tile=config.fog?std::min(tile,uint8_t(1)):2;
  if(!config.fog)return;
  const int hour=Community::hour(tick);
  const bool night=managed&&(hour>=21||hour<6);
  auto reveal=[&](int id){
    auto& u=objects[id];
    if(!u.active()||u.owner<0)return;
    float radius=u.kind==Tower?25.f:u.kind==Town?24.f:building(u.kind)?12.f:
      u.kind==Bowman?18.f:military(u.kind)?15.f:12.f;
    if(night)radius*=u.kind==Tower?.84f:.65f;
    sight[u.owner].reveal(u.p,radius);
  };
  for(int id:actors)reveal(id);
  for(int id:structures)reveal(id);
  for(int i=0;i<players;i++)for(int j=i+1;j<players;j++)if(allied(i,j))
    for(size_t k=0;k<sight[i].tiles.size();k++){
      sight[i].tiles[k]=sight[j].tiles[k]=std::max(sight[i].tiles[k],sight[j].tiles[k]);
    }
}
bool World::visible(int player,const Object& o)const{
  if(o.inside)return false;
  if(finished()||!config.fog||player<0||allied(player,o.owner)||o.kind==Post||o.kind==Crag)return true;
  return sight[player].at(o.p)>=(o.owner<0?1:2);
}
World::World(Settings settings,Layout layout):config(std::move(settings)){
  if(!config.valid())throw std::invalid_argument("Select at least two opposing teams.");
  if(layout)layout(*this);else generate();
  rebuild();vision();
}
int World::spawn(Kind k,int owner,Point p,bool finished){
  if(objects.size()>=maxObjects)return 0;
  int id=int(objects.size());
  Object& o=objects.emplace_back();
  o.id=id; o.kind=k;o.owner=owner;o.p=o.prev=o.anchor=clampToMap(p,spec(k).radius+.1f);
  o.hp=o.maxHp=spec(k).hp+(k==Spear && config.slots[owner].faction==Faction::Greek?18:0);
  o.built=finished?spec(k).seconds*tickRate*100:0;
  if(!finished)o.hp=std::max(1,o.hp/9);
  o.angle=o.lastAngle=building(k)?0.f:owner>=0?(o.p.x<0?pi*.5f:-pi*.5f):random(id+config.seed)*2*pi;
  o.gait=random(id+config.seed)*2*pi;
  if(mobile(k)){
    o.appearance=config.seed+id;
    for(auto& style:o.outfit.worn)style.fit=people::bodyFor(o.appearance);
    actors.push_back(id);
    sides[owner].population+=population(k);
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
  switch (count()) {
  case 2: return {{{-46,0},{46,0}}};
  case 3: return {{{-48,-32},{48,-32},{0,49}}};
  default: return {{{-47,-43},{47,-43},{-47,43},{47,43}}};
  }
}
void World::generate(){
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
      side.base=spawn(Town,i,p,false);
      spawn(House,i,at(-7,2),false);
      spawn(House,i,at(-7,-4),false);
    }else{
    side.base=spawn(Town,i,p);
    spawn(House,i,at(-7,2));
    spawn(Barracks,i,at(7,-5));
    spawn(Farm,i,at(-5,-6));
    spawn(Depot,i,at(5,8));
    }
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
    // Founding households start with the same recruitment and growth
    // opportunities on every seat. Later generations retain random fits.
    std::array<int,2> founders{};
    for(int n=0;n<int(goals.size());n++){
      auto& worker=objects[spawn(Worker,i,at(-3.4f+n,.48f*std::sin(float(n))+5.21f))];
      if(managed){
        auto fit=people::bodyFor(worker.appearance);
        while(founders[int(fit)]>=4){
          worker.appearance=hash(worker.appearance+0x9e3779b9u);
          fit=people::bodyFor(worker.appearance);
        }
        ++founders[int(fit)];
        for(auto& item:worker.outfit.worn)item.fit=fit;
      }
      if(!managed&&goals[n])issue(worker,{Task::Gather,goals[n]});
    }
    if(managed)continue;
    for(int n=0;n<5;n++){
      auto& soldier=objects[spawn(n==4?Bowman:n%2?Spear:Guard,i,at(8.5f+(n%2)*1.5f,n*1.13f-1.05f))];
      soldier.angle=soldier.lastAngle=std::atan2(-p.x,-p.z);
    }
  }
  if(config.map==Map::Crossroads){
    for(float x:{-24.f,24.f})for(float z:{-12.f,12.f})spawn(Post,-1,{x,z});
  }else{
    // In a three-town Frontier the third storehouse sits on the usual post.
    spawn(Post,-1,{0,-31});
    spawn(Post,-1,{0,managed&&config.map==Map::Frontier&&config.count()==3?0.f:31.f});
  }
  // Protect the outer lanes and their residents from random deposits.
  const float settlementRadius=managed&&config.map==Map::Frontier?34.f:21.f;
  auto spaceFor=[&](Point p,float r){
    if(clampToMap(p,r+1).x!=p.x||clampToMap(p,r+1).z!=p.z)return false;
    for(const auto& realm:sides) if(realm.base && (p-realm.capital).sq()<sq(r+settlementRadius))return false;
    for(auto& o:objects)if(o.id && !mobile(o.kind) && (p-o.p).sq()<sq(r+o.radius()+.38f))return false;
    return true;
  };
  if(config.map==Map::Ridge)for(float s:{-1.f,1.f})for(int i=0;i<20;i++){
    Point p{s*(11+3*std::sin(i*.37f)),(i-9.5f)*7};
    if(std::abs(p.z)<9||(std::abs(p.z)>23 && std::abs(p.z)<38))continue;
    if(spaceFor(p,3.26f))spawn(Crag,-1,p);
  }
  uint32_t state=config.seed+uint32_t(config.map)*2134;
  auto rnd=[&]{return random(++state);};
  for(int i=0;i<62;i++){
    Point p={(rnd()-.5f)*144,(rnd()-.5f)*144};
    Kind k=i<28?Tree:i<40?Ore:i<51?Rock:Berries;
    // On the Frontier, woodland and ore come from finite local stands.
    if(managed&&config.map==Map::Frontier&&(k==Tree||k==Ore))continue;
    int n=i<28?(config.map==Map::Crossroads?15:9):3;
    for(int j=0;j<n;j++){
      float a=j*2.399963f+.52f*rnd(),r=std::sqrt(float(j))*(k==Tree?2.06f:3.28f);
      Point pos=p+Point{std::sin(a),std::cos(a)}*r;
      if(spaceFor(pos,spec(k).radius))spawn(k,-1,pos);
    }
  }
  for(int k=0;k<4;k++){
    Point pos{(k%2?1.f:-1.f)*5.4f, (k>=2?1.f:-1.f)*5.4f};
    if(spaceFor(pos,1.65f))spawn(k%2?Ore:Rock,-1,pos);
  }
}
void World::rebuild(){
  space.reset(objects.size(),changed);
  for(int id:actors)if(objects[id].active())space.add(id,objects[id].p,objects[id].radius());
  for(int id:structures)if(valid(id))space.add(id,objects[id].p,objects[id].radius());
  if(!changed)return;
  nav.rebuild();
  hasWalls=false;
  for(auto& o:objects)if(o.id&&!mobile(o.kind)&&o.alive()){
    if((o.kind==Pasture||(managed&&o.kind==Farm))&&o.complete())continue;
    if(managed&&o.kind==Wall&&!o.raisedWall())continue;
    if(!building(o.kind))space.addTerrain(o.id,o.p);
    hasWalls|=o.kind==Kind::Wall;
    nav.obstacle(o.p,o.kind==Kind::Tree?.39f:o.radius());
  }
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
