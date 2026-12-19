#include "world.hpp"
#include "town/community.hpp"
#include <format>

namespace battle::rts {
using enum Kind;

float World::range(const Object& u)const{
  if(u.kind!=Bowman)return spec(u.kind).reach;
  return spec(Bowman).reach+(sides[u.owner].has(Tech::Fletching)?2:0)+
         (config.slots[u.owner].faction==Faction::Medieval?2:0);
}
int World::armour(const Object& u)const{
  if(u.owner<0)return 0;
  auto& side=sides[u.owner];
  int a=spec(u.kind).armour;
  if(building(u.kind))return a+(side.has(Tech::Masonry)?4:0);
  if(side.has(Tech::Armour) && military(u.kind) && u.kind!=Ram)a+=2;
  if(u.kind==Guard && config.slots[u.owner].faction==Faction::Rome)a+=2;
  return a;
}
int World::damage(const Object& u,const Object& v)const{
  int d=spec(u.kind).attack;
  auto& side=sides[u.owner];
  if(u.kind==Spear && config.slots[u.owner].faction==Faction::Greek)d+=4;
  if(u.kind==Spear && v.kind==Champion)d+=17;
  if(u.kind==Guard && v.kind==Bowman)d+=8;
  if(u.kind==Bowman){
    if(side.has(Tech::Fletching))d+=3;
    if(v.kind==Spear)d+=config.slots[v.owner].faction==Faction::Greek?3:6;
    if(building(v.kind)||v.kind==Ram)d/=3;
  }
  if(u.kind==Ram && !building(v.kind))d=5;
  if(building(u.kind))d+=int(u.sheltered.size())*3;
  if((u.kind==Guard||u.kind==Spear||u.kind==Champion) && side.has(Tech::Blades))d+=4;
  return std::max(1,d-armour(v));
}
namespace {
// Merchants and workers can cross neighbouring districts. An automatic
// sentry protects the town without starting a feud over a shared woodlot.
// Explicit target orders, player attack-moves and expeditions still engage.
bool standDown(const Object& u,const Object& v){
  if(!u.order.sentry && !building(u.kind) && u.order.task!=Task::Idle && u.order.task!=Task::Guard)
    return false;
  if(v.order.sentry)return true;
  if(v.controlled()||v.order.task==Task::Attack||v.order.task==Task::AttackMove)return false;
  return v.kind==Worker||v.kind==Trader||building(v.kind);
}
// An attack-move uses the open gate, even after defeating the last sentry.
// Only a failed route authorises a breach. A gate opening or a section
// falling restores the original order. Explicit targets remain in force.
bool bypass(const Navigation& nav,const Object& u,const Object& target){
  if(u.order.task!=Task::AttackMove||u.order.sentry)return false;
  if(target.hasCover())return !nav.separated(u.p,u.order.p);
  return u.kind!=Bowman&&nav.separated(u.p,target.p);
}
}
int World::acquire(const Object& u,float radius)const{
  int best=0;
  float score=1.e7f;
  space.around(u.p,radius+4.5f,[&](int id){
    const auto& v=objects[id];
    if(!v.active() || !enemy(u.owner,v.owner) || !visible(u.owner,v))return;
    if((managed&&standDown(u,v))||safeConduct(u.owner,v))return;
    if(u.order.raid&&!military(v.kind)&&!fortification(v.kind)&&v.kind!=Tower&&v.order.task!=Task::Attack&&
       !(v.controlled()&&striking(v.stance)))return;
    if((building(u.kind)&&building(v.kind))||(u.kind==Ram&&!building(v.kind)))return;
    float d=distance(v.p,u.p)-v.radius();
    if(d>radius)return;
    if(managed&&hasWalls&&bypass(nav,u,v))return;
    if(managed&&hasWalls&&u.order.task==Task::Guard&&u.kind!=Bowman&&wallCover(u.p,v.p))return;
    // Marching units spread along the line. Direct target orders have
    // priority over this preference, including player focus fire.
    if(managed&&mobile(v.kind)&&u.order.task==Task::AttackMove)
      d+=std::min(5,v.pursuers)*1.28f;
    float preference=d+(!military(v.kind)?3.f:0)+(building(v.kind)&&u.kind!=Ram?10.f:0)+(barrier(v.kind)?5.f:0);
    if(preference<score){score=preference;best=id;}
  });
  return best;
}
bool World::attack(Object& u){
  const bool fixed=building(u.kind);
  const bool ranged=fixed||u.kind==Bowman;
  const float reach=range(u);
  if(fixed && u.delay>0)--u.delay;
  if(u.order.task==Task::Move || u.order.task==Task::Garrison)return false;
  if(u.order.task==Task::Attack){
    if(!valid(u.order.target)||!objects[u.order.target].active()||
       (u.order.response&&safeConduct(u.owner,objects[u.order.target]))){
      u.swing=-1;u.enemy=0;next(u);return false;
    }
    if(!visible(u.owner,objects[u.order.target])){
      u.enemy=0;u.swing=-1;u.order.task=Task::AttackMove;return false;
    }
    u.enemy=u.order.target;u.order.p=objects[u.enemy].p;
  }
  float scan=fixed||u.order.task==Task::Guard?reach:std::max(reach+1, u.order.task==Task::Idle?7.f:10.f);
  if(u.enemy && u.order.task!=Task::Attack && valid(u.enemy)){
    const auto& v=objects[u.enemy];
    if((managed&&(standDown(u,v)||(hasWalls&&bypass(nav,u,v))))||safeConduct(u.owner,v)){
      u.enemy=0;u.swing=-1;
    }
  }
  if(u.enemy && (!valid(u.enemy)||!objects[u.enemy].active()||!visible(u.owner,objects[u.enemy])||
    (u.order.task!=Task::Attack && distance(u.p,objects[u.enemy].p)>scan+objects[u.enemy].radius()+2.f))){
    u.enemy=0;u.swing=-1;
  }
  if(u.order.raid&&u.enemy&&u.swing<0&&(tick+u.id)%15==0){
    auto& foe=objects[u.enemy];
    if(mobile(foe.kind)&&foe.pursuers>=3&&distance(u.p,foe.p)>reach+foe.radius()+1.f)
      u.enemy=0;
  }
  if(!u.enemy && (tick+u.id)%5==0){
    u.enemy=acquire(u,scan);
    if(managed&&u.enemy&&mobile(objects[u.enemy].kind))++objects[u.enemy].pursuers;
  }
  if(!u.enemy)return false;
  auto& v=objects[u.enemy];
  Point delta=v.p-u.p;
  float dist=distance(v.p,u.p)-v.radius();
  if(u.swing<0 && dist>reach){
    if(fixed||u.order.task==Task::Guard){u.enemy=0;return false;}
    if(u.order.task==Task::Idle && distance(u.p,u.anchor)>9.f){u.enemy=0;return false;}
    return !approach(u,v,reach);
  }
  // A spear's numerical reach can exceed the thickness of a wall. Try
  // the actual route around it, preserving a player's focused target.
  if(!ranged&&managed&&hasWalls){
    int wall=wallCover(u.p,v.p);
    if(wall&&wall!=v.id){
      u.swing=-1;
      if(u.order.task==Task::Guard){u.enemy=0;return false;}
      walk(u,v.p,.32f);
      return true;
    }
  }
  if(!fixed)u.angle=std::atan2(delta.x,delta.z);
  int duration=spec(u.kind).cooldown;
  if(u.swing>=0 && tick-u.swing>=duration)u.swing=-1;
  if(u.swing<0 && !u.delay && dist<=reach && (fixed ||std::abs(wrap(u.angle-u.lastAngle))<.66f)){
    u.swing=tick;u.delay=duration;
    uint32_t dice=hash(config.seed+uint32_t(u.id)*537u+tick*179u);
    u.checked=false;
    u.strike=u.kind==Spear||u.kind==Ram?Strike::thrust:Strike(dice%4);
    if(managed&&u.kind==Bowman){
      // The draw animation and the release must agree. A formation can
      // loft a volley over its own ranks. Direct focus orders shoot flat.
      u.strike=Strike::thrust;
      const float length=distance(v.p,u.p);
      if((u.order.task!=Task::Attack||u.order.response)&&mobile(v.kind)&&length>=3.f){
        const auto direction=delta.unit();
        space.around(u.p+delta*.5f,length*.5f+.6f,[&](int id){
          if(u.strike==Strike::overhead||id==u.id)return;
          const auto& other=objects[id];
          if(!other.active()||!allied(u.owner,other.owner)||!military(other.kind))return;
          const auto offset=other.p-u.p;
          const float along=dot(direction,offset);
          if(along>0&&along<length&&std::abs(dot(right(direction),offset))<other.radius()+.12f)
            u.strike=Strike::overhead;
        });
      }
    }
    if(!v.controlled()&&!ranged&&u.kind!=Ram&&(v.kind==Guard||v.kind==Champion||v.kind==Spear)&&
       dot(delta.unit(),{std::sin(v.angle),std::cos(v.angle)})<-.48f && dice%100<21){
      v.parrying=tick+int(duration*contact);
    }
  }
  if(u.swing>=0 && tick-u.swing==int(duration*contact)){
    if(dist>reach+(ranged?1.5f:.29f))return true;
    if(ranged){
      const float length=distance(v.p,u.p);
      int flight=std::max(3,int(length*tickRate/24));
      const bool archer=managed&&!fixed;
      auto impact=v.p+v.velocity*(flight*tickSeconds*(archer?1.f:.75f));
      if(archer&&u.strike==Strike::overhead){
        // At 45 degrees, horizontal range is g*t^2/2. Aim through the
        // far shoulder and lead only the next few steps of a melee.
        flight=std::max(3,int(std::ceil(tickRate*std::sqrt(2.f*length/Missile::gravity))));
        impact=v.p+v.velocity*.15f+delta.unit()*(.75f*v.radius());
      }
      bool focused=u.order.task==Task::Attack&&!u.order.response;
      Missile shot{u.owner,u.id,v.id,tick,tick+flight,damage(u,v),u.p,
                   archer?clampToMap(impact):impact,fixed};
      shot.focused=focused;
      shot.low=archer&&v.lowTarget();
      missiles.push_back(shot);
    }else if(!v.controlled()&&v.parrying==tick&&u.kind!=Ram){
      effect(Effect::Parry,v);u.checked=true;
    }else hits.push_back({u.id,v.id,damage(u,v),u.strike!=Strike::thrust && u.kind!=Worker});
  }
  return true;
}
void World::evict(Object& b){
  for(int id:b.sheltered){
    auto& u=objects[id];
    u.inside=0;
    u.p=u.prev=nearby(b.p,b.radius()+.96f,id*71);
    issue(u,{});
  }
  b.sheltered.clear();
}
void World::kill(Object& v,int from,bool sever){
  if(v.killed>=0)return;
  v.hp=0;v.killed=tick;v.enemy=0;
  if(v.owner<0){changed=true;return;}
  auto& side=sides[v.owner];
  if(from>0){
    ++sides[objects[from].owner].slain;
    ++objects[from].kills;
  }
  if(mobile(v.kind)){
    side.population-=population(v.kind);
    if(v.kind==Ram || v.kind==Trader)effect(Effect::Rubble,v);
    else{
      if(sever)v.lost=std::array{4,7,10,12}[hash(tick+v.id*501u)%4];
      Point dir=from?(v.p-objects[from].p).unit():Point{0,1};
      v.impact=dir;
      effect(Effect::Fatal,v,v.lost,dir);
    }
  }else{
    changed=true;
    if(v.complete())side.capacity-=beds(v.kind);
    for(auto& item:v.queue){
      if(item.unit!=Kind::Count)side.reserved-=population(item.unit);
      else side.pending&=~(1u<<int(item.upgrade));
    }
    evict(v);v.queue.clear();
    effect(Effect::Rubble,v);
    if(v.kind==Town){
      side.base=nearest(v.owner,v.p,Town);
      if(side.base)side.capital=objects[side.base].p;
    }
  }
  v.pending.clear();v.route.clear();
  remains.push_back(v.id);
}
bool World::nearTown(int player,Point p)const{
  if((p-sides[player].capital).sq()<sq(29.f))return true;
  for(int id:structures){
    const auto& b=objects[id];
    if(b.owner==player&&b.alive()&&(p-b.p).sq()<sq(16.f+b.radius()))return true;
  }
  return false;
}
void World::hurt(Community* host){
  impacts(host);
  for(const auto& h:hits){
    auto& v=objects[h.to];
    if(!v.active())continue;
    auto& a=objects[h.from];
    const int amount=host&&v.controlled()?host->defend(v,a,h.amount,h.projectile,h.release):h.amount;
    if(host&&a.controlled())
      host->feedback(a,amount==0?Result::Deflected:amount>=v.hp?Result::Kill:Result::Hit);
    if(!amount)continue;
    if(!h.projectile&&a.stance==Stance::Bash&&mobile(v.kind)&&v.kind!=Ram){
      v.delay=std::max(v.delay,10);
      v.swing=-1;
      if(v.controlled())v.pose(Stance::Ready,tick);
    }
    v.hurt=tick;
    Realm& side=sides[v.owner];
    // A soldier fighting on an expedition is not a raid on their own town.
    if((side.warning<0||side.warning+tickRate*11<tick||v.kind==Town)&&
       (!managed||!military(v.kind)||nearTown(v.owner,v.p))){
      if(side.warning+tickRate*7<tick)notify(v.owner,"Under attack",v.p);
      side.warning=tick;side.alarm=v.p;
    }
    if(v.hp<=amount)kill(v,h.from,h.sever);
    else{
      v.hp-=amount;
      if(mobile(v.kind)&&v.kind!=Ram&&v.kind!=Trader){
        v.stagger=tick;
        effect(Effect::Wound,v,0,(v.p-a.p).unit());
        if(!managed && v.kind==Worker && v.order.task!=Task::Attack && v.order.task!=Task::Move && side.base){
          auto& hall=objects[side.base];
          if(int(hall.sheltered.size())<garrisonLimit(Town))issue(v,{Task::Garrison,side.base,hall.p});
          else issue(v,{Task::Move,0,nearby(hall.p,5,v.id)});
        }
      }else effect(Effect::Dust,v);
    }
  }
  hits.clear();
}
void World::lose(int player){
  auto& realm=sides[player];
  if(realm.defeated>=0)return;
  realm.defeated=tick;
  for(int id:structures)if(objects[id].owner==player&&valid(id))kill(objects[id],0);
  for(int id:actors)if(objects[id].owner==player&&valid(id))kill(objects[id],0);
  notify(-1,config.slots[player].name+" has fallen.",realm.capital);
}
void World::victory(){
  int team=-1;
  bool contested=false;
  for(int i=0;i<players;i++){
    if(sides[i].defeated>=0)continue;
    if(!valid(sides[i].base)){lose(i);continue;}
    if(team!=-1 && team!=config.slots[i].team)contested=true;
    team=config.slots[i].team;
  }
  if(!contested)winner=team<0?players:team;
}
void World::step(){
  // A managed world may be a guest mirror. Only its host owns a Community.
  if(!managed)advance(nullptr);
}
void World::advance(Community* host){
  if(finished())return;
  ++tick;
  for(int i=0;i<players;i++)if(sides[i].automated && sides[i].defeated<0 && (tick+3*i)%tickRate==0)ai(i);
  if(tick%tickRate==0){
    auto dead=[&](int id){return !valid(id);};
    std::erase_if(actors,dead);std::erase_if(structures,dead);std::erase_if(sources,dead);
    std::erase_if(remains,[&](int id){return tick-objects[id].killed>tickRate*22;});
    std::erase_if(shafts,[&](const EmbeddedArrow& a){return tick-a.tick>EmbeddedArrow::life||
        (a.surface&&!valid(a.surface));});
    std::erase_if(effects,[&](auto& fx){return tick-fx.tick>(fx.type==Effect::Fatal?20:3)*tickRate;});
  }
  rebuild();
  if(tick%4==0)vision();
  updateStock();
  if(managed){
    for(int id:actors)objects[id].pursuers=0;
    for(int id:actors){
      const auto& u=objects[id];
      if(u.active()&&valid(u.enemy)&&mobile(objects[u.enemy].kind))++objects[u.enemy].pursuers;
    }
  }
  for(int id:actors)if(objects[id].active())unit(objects[id],host);
  motion();
  if(host&&settlementRoads&&tick%(tickRate/4)==0)sampleTraffic();
  hurt(host);
  // Settle all casualties in this volley before choosing a winning team.
  // A child can move to a vacant home and grow up there. A foundation
  // alone cannot be completed without a surviving adult.
  if(host&&householdVictory){
    for(int player=0;player<players;++player){
      if(sides[player].defeated>=0||!valid(sides[player].base))continue;
      const auto& town=host->view(player);
      if(std::ranges::any_of(town.adults,[&](const Resident& r){return valid(r.id);}))continue;
      const bool heirs=std::ranges::any_of(town.families,[](const Family& f){return !f.children.empty();});
      if(heirs&&objects.size()<maxObjects&&std::ranges::any_of(structures,[&](int id){
           const auto& b=objects[id];
           return b.owner==player&&residence(b.kind)&&b.alive()&&b.complete();
         }))continue;
      lose(player);
    }
  }
  victory();
}
} // namespace battle::rts
