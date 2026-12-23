#include "world.hpp"
#include "town/community.hpp"
#include <format>

namespace battle::rts {
using enum Kind;

float World::range(const Object& u)const{
  if(u.stone())return 8.4f;
  if(u.stick())return 1.31f;
  if(managed&&u.bare())return .91f;
  const Kind technique=managed?u.attackKind():u.kind;
  if(technique!=Bowman)return spec(technique).reach;
  return spec(Bowman).reach+(sides[u.owner].has(Tech::Fletching)?2:0)+
         (faction(u.owner)==Faction::Medieval?2:0);
}
int World::armour(const Object& u)const{
  if(u.owner<0)return 0;
  auto& side=sides[u.owner];
  int a=spec(u.kind).armour;
  if(building(u.kind))return a+(side.has(Tech::Masonry)?4:0);
  if(managed&&u.kind!=Ram){
    switch(u.arms.coat){
      case Resource::HideCoat:a=1;break;
      case Resource::Gambeson:a=2;break;
      case Resource::Mail:a=4;break;
      case Resource::Plate:a=6;break;
      default:return 0;
    }
  }
  if(side.has(Tech::Armour) && military(u.kind) && u.kind!=Ram)a+=2;
  if(u.kind==Guard && faction(u.owner)==Faction::Rome)a+=2;
  return a;
}
int World::power(const Object& u)const{
  if(u.owner<0)return 0;
  if(u.stone())return 6;
  if(u.stick())return 8;
  const Kind k=managed?u.attackKind():u.kind;
  int d=spec(k).attack;
  auto& side=sides[u.owner];
  if(k==Spear && faction(u.owner)==Faction::Greek)d+=4;
  if(k==Bowman && side.has(Tech::Fletching))d+=3;
  if(building(u.kind))d+=int(u.sheltered.size())*3;
  if((k==Guard||k==Spear||k==Champion) && side.has(Tech::Blades))d+=4;
  if(managed&&u.kind==Worker&&k!=Worker)d=d*3/4;
  return d;
}
namespace {
bool covered(const Object &v,Point source){
  // FPS guarding checks stamina and facing at impact in Community::defend.
  return !v.controlled()&&v.shieldCovers(source);
}
// A crowd can fight the crew or escort, but cannot punch a castle down.
bool softTargetOnly(const Object& u,const Object& v){
  return (building(v.kind)||v.kind==Ram)&&(u.bare()||u.stick()||u.stone());
}
}
int World::projectileDamage(int force,bool tower,Point release,const Object& v,bool stone)const{
  if(stone){
    if(building(v.kind)||v.kind==Ram)return 0;
    return std::max(0,force-armour(v)-(covered(v,release)?4:0));
  }
  if(!tower){
    if((managed?v.attackKind():v.kind)==Spear)force+=faction(v.owner)==Faction::Greek?3:6;
    if(building(v.kind)||v.kind==Ram)force/=3;
  }
  return std::max(1,force-armour(v)-(managed&&covered(v,release)?4:0));
}
int World::damage(const Object& u,const Object& v)const{
  const Kind k=managed?u.attackKind():u.kind;
  int d=power(u);
  if(u.stone())return projectileDamage(d,false,u.p,v,true);
  if(u.stick()||(managed&&u.bare())){
    if(softTargetOnly(u,v))return 0;
    return std::max(0,d-armour(v)-(covered(v,u.p)?2:0));
  }
  if(k==Bowman||building(k))return projectileDamage(d,k!=Bowman,u.p,v);
  if(k==Spear && v.kind==Champion)d+=17;
  if(k==Guard && (managed?v.attackKind():v.kind)==Bowman)d+=8;
  if(k==Ram && !building(v.kind))d=5;
  return std::max(1,d-armour(v)-(managed&&covered(v,u.p)?2:0));
}
namespace {
// Merchants and workers can cross neighbouring districts. An automatic
// sentry protects the town without starting a feud over a shared woodlot.
// Explicit target orders, player attack-moves and expeditions still engage.
bool standDown(const Object& u,const Object& v){
  if(!u.order.sentry && !building(u.kind) && u.order.task!=Task::Idle && u.order.task!=Task::Guard)
    return false;
  if(v.order.sentry)return true;
  if(v.recon||v.armedThreat())return false;
  return v.kind==Worker||v.kind==Trader||building(v.kind);
}
// A ram approaching a barred entrance should not circle the entire fort
// because somebody is walking through a distant postern. This exception
// applies only to a gate directly between the ram and its marching order.
bool ramGate(const Object& u,const Object& gate){
  if(u.kind!=Ram||gate.kind!=Gate||gate.gateOpen()||!gate.hasCover()||
     u.order.task!=Task::AttackMove||u.order.sentry)return false;
  const auto to=gate.p-u.p, march=u.order.p-u.p;
  const float along=dot(to,march);
  return to.sq()<=sq(9.f)&&along>0&&along<march.sq()&&
         sq(dot(to,right(march)))<=sq(gate.radius()+.5f*u.radius())*march.sq();
}
// Other attack-moves use open gates. Only a failed route authorises a
// breach. Explicit targets remain in force.
bool bypass(const Navigation& nav,const Object& u,const Object& target){
  if(u.order.task!=Task::AttackMove||u.order.sentry)return false;
  const auto via=u.kind==Ram?Passage::Siege:Passage::Foot;
  if(target.hasCover())return target.gateOpen()||(!ramGate(u,target)&&!nav.separated(u.p,u.order.p,via));
  return !u.bow()&&!u.stone()&&nav.separated(u.p,target.p,via);
}
}
int World::acquire(const Object& u,float radius)const{
  int best=0;
  float score=1.e7f;
  space.around(u.p,radius+4.5f,[&](int id){
    const auto& v=objects[id];
    if(!v.active() || !enemy(u.owner,v.owner) || !visible(u.owner,v))return;
    if(managed&&softTargetOnly(u,v))return;
    if((managed&&standDown(u,v))||safeConduct(u.owner,v))return;
    if(u.order.raid&&!v.armedThreat()&&!fortification(v.kind)&&v.kind!=Tower&&v.order.task!=Task::Attack&&
       !(v.controlled()&&striking(v.stance)))return;
    if((building(u.kind)&&building(v.kind))||(u.kind==Ram&&!building(v.kind)))return;
    float d=distance(v.p,u.p)-v.radius();
    if(d>radius)return;
    if(managed&&hasWalls&&bypass(nav,u,v))return;
    if(managed&&hasWalls&&u.order.task==Task::Guard&&!u.bow()&&!u.stone()&&wallCover(u.p,v.p))return;
    // Marching units spread along the line. Direct target orders have
    // priority over this preference, including player focus fire.
    if(managed&&mobile(v.kind)&&u.order.task==Task::AttackMove)
      d+=std::min(5,v.pursuers)*1.28f;
    float preference=d+(!v.armedThreat()?3.f:0)+(building(v.kind)&&u.kind!=Ram?10.f:0)+(barrier(v.kind)?5.f:0);
    if(managed&&ramGate(u,v))preference-=20.f;
    if(preference<score){score=preference;best=id;}
  });
  return best;
}
Point World::stoneOrigin(const Object& u)const{
  const auto dir=drive::forward(u.angle);
  const auto hand=clampToMap(u.p+dir*(.42f*steady::cos(u.lookPitch))-right(dir)*.10f);
  // At point-blank range the hand may already be beyond a shut gate.
  return wallCover(u.p,hand)?u.p:hand;
}

void World::launch(Object& u,Missile shot,Community* host){
  if(shot.stone){
    if(!u.stone())return;
    u.loosedStone=true;
    if(host)host->spentStone(u);
    else if(!--u.stones)u.arms.weapon=Resource::Count;
  }
  missiles.push_back(shot);
}

bool World::attack(Object& u,Community* host){
  const bool fixed=building(u.kind);
  const bool stone=u.stone();
  const bool ranged=fixed||stone||(managed?u.bow():u.kind==Bowman);
  const float reach=range(u);
  int duration=managed||stone||u.stick()||u.throwing()?u.cooldown():spec(u.kind).cooldown;
  const bool recovered=u.swing>=0&&tick-u.swing>=duration;
  if(recovered){
    u.swing=-1;
    u.loosedStone=false;
    if(managed)duration=u.cooldown();
  }else if(u.loosedStone&&u.swing>=0){
    // A final throw must finish before shorter fist reach changes target
    // acquisition or a new attack reuses the throw's contact frame.
    return true;
  }
  // A civilian who was hit can answer once, at arm's length or with
  // the stone already in hand. Never chase or switch to a bystander.
  if(u.countering()){
    const auto id=u.order.target;
    if(recovered||!valid(id)||u.enemy!=id||!objects[id].active()||!enemy(u.owner,objects[id].owner)||
       !visible(u.owner,objects[id])||safeConduct(u.owner,objects[id])||
       (u.swing<0&&distance(u.p,objects[id].p)>reach+objects[id].radius())||
       (!ranged&&wallCover(u.p,objects[id].p))){
      next(u);
      return false;
    }
  }
  if(fixed && u.delay>0)--u.delay;
  if(u.order.task==Task::Move || u.order.task==Task::Garrison)return false;
  if(u.order.task==Task::Attack){
    if(!valid(u.order.target)||!objects[u.order.target].active()||
       !enemy(u.owner,objects[u.order.target].owner)||(managed&&softTargetOnly(u,objects[u.order.target]))||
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
    if(!enemy(u.owner,v.owner)||(managed&&((!u.countering()&&standDown(u,v))||softTargetOnly(u,v)||
       (hasWalls&&bypass(nav,u,v))))||safeConduct(u.owner,v)){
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
  // Finish the committed blow, then answer a new threat. Marchers
  // attacking a store should not keep chopping the door while a guard
  // stabs them. An explicit focus order always retains its target.
  if(managed&&u.enemy&&u.swing<0&&!fixed&&!u.order.sentry&&
     (u.order.task==Task::AttackMove||u.order.task==Task::Patrol)&&
     (recovered||(tick+u.id)%5==0)){
    auto& previous=objects[u.enemy];
    // Keep a combatant once selected. Rear ranks should not oscillate
    // between two equally reachable opponents as nearby units pile in.
    if(!u.countering()&&!previous.armedThreat()&&!ramGate(u,previous)){
      const int nextThreat=acquire(u,u.kind==Ram?scan:std::min(scan,reach+1.f));
      if(nextThreat&&nextThreat!=u.enemy&&(objects[nextThreat].armedThreat()||ramGate(u,objects[nextThreat]))){
        if(mobile(previous.kind)&&previous.pursuers)--previous.pursuers;
        u.enemy=nextThreat;
        if(mobile(objects[nextThreat].kind))++objects[nextThreat].pursuers;
      }
    }
  }
  if(!u.enemy && (tick+u.id)%5==0){
    u.enemy=acquire(u,scan);
    if(managed&&u.enemy&&mobile(objects[u.enemy].kind))++objects[u.enemy].pursuers;
  }
  if(!u.enemy)return false;
  auto& v=objects[u.enemy];
  Point delta=v.p-u.p;
  float dist=distance(v.p,u.p)-v.radius();
  // A gate's placement radius measures half of its width. Aim a ram at
  // the panel itself so its head reaches the timber on the contact tick.
  float contactReach=reach;
  if(u.kind==Ram&&v.raisedWall()){
    Point normal{steady::sin(v.angle),steady::cos(v.angle)};
    const auto line=delta.unit();
    const float face=std::min(v.halfDepth()/std::max(.001f,std::abs(dot(line,normal))),
                              v.halfSpan()/std::max(.001f,std::abs(dot(line,right(normal)))));
    contactReach=std::min(reach,2.49f+face-v.radius());
  }
  if(u.swing<0 && dist>contactReach){
    if(fixed||u.order.task==Task::Guard){u.enemy=0;return false;}
    if(u.order.task==Task::Idle && distance(u.p,u.anchor)>9.f){u.enemy=0;return false;}
    return !approach(u,v,contactReach);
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
  if(!fixed)u.angle=steady::atan2(delta.x,delta.z);
  if(u.swing<0 && !u.delay && dist<=contactReach && (fixed ||std::abs(wrap(u.angle-u.lastAngle))<.66f)){
    u.swing=tick;u.delay=duration;
    uint32_t dice=hash(config.seed+uint32_t(u.id)*537u+tick*179u);
    u.checked=false;
    u.loosedStone=false;
    u.strike=(managed?u.spear():u.kind==Spear)||u.kind==Ram?Strike::thrust:Strike(dice%4);
    if(stone)u.strike=Strike::overhead;
    else if(managed&&(u.bare()||u.stick()))u.strike=dice%2?Strike::left:Strike::right;
    if(managed&&u.bow()){
      // The draw animation and the release must agree. A formation can
      // loft a volley over its own ranks. Direct focus orders shoot flat.
      u.strike=Strike::thrust;
      const float length=distance(v.p,u.p);
      if((u.order.task!=Task::Attack||u.order.response)&&mobile(v.kind)&&length>=3.f){
        const auto direction=delta.unit();
        space.around(u.p+delta*.5f,length*.5f+.6f,[&](int id){
          if(u.strike==Strike::overhead||id==u.id)return;
          const auto& other=objects[id];
          if(!other.active()||!allied(u.owner,other.owner)||!other.armedThreat())return;
          const auto offset=other.p-u.p;
          const float along=dot(direction,offset);
          if(along>0&&along<length&&std::abs(dot(right(direction),offset))<other.radius()+.12f)
            u.strike=Strike::overhead;
        });
      }
    }
    const bool parry=managed?v.shield():(v.kind==Guard||v.kind==Champion||v.kind==Spear);
    if(!v.controlled()&&!ranged&&u.kind!=Ram&&parry&&
       dot(delta.unit(),{steady::sin(v.angle),steady::cos(v.angle)})<-.48f && dice%100<21){
      v.parrying=tick+int(duration*contact);
    }
  }
  if(u.swing>=0 && tick-u.swing==int(duration*contact)){
    if(dist>contactReach+(ranged?1.5f:.29f))return true;
    if(ranged){
      const Point origin=stone?stoneOrigin(u):u.p;
      const float length=distance(v.p,origin);
      int flight=std::max(3,int(length*tickRate/(stone?13.f:24.f)));
      const bool archer=managed&&!fixed&&!stone;
      auto impact=v.p+v.velocity*(flight*tickSeconds*(archer?1.f:.75f));
      if(archer&&u.strike==Strike::overhead){
        // At 45 degrees, horizontal range is g*t^2/2. Aim through the
        // far shoulder and lead only the next few steps of a melee.
        flight=std::max(3,int(std::ceil(tickRate*std::sqrt(2.f*length/Missile::gravity))));
        impact=v.p+v.velocity*.15f+delta.unit()*(.75f*v.radius());
      }
      bool focused=u.order.task==Task::Attack&&!u.order.response;
      Missile shot{u.owner,u.id,v.id,tick,tick+flight,managed||stone?power(u):damage(u,v),origin,
                   archer||stone?clampToMap(impact):impact,fixed};
      shot.focused=focused;
      shot.low=archer&&v.lowTarget();
      shot.stone=stone;
      launch(u,shot,host);
    }else if(!v.controlled()&&v.parrying==tick&&u.kind!=Ram&&(!managed||v.shieldCovers(u.p))){
      effect(Effect::Parry,v);u.checked=true;
    }else hits.push_back({u.id,v.id,damage(u,v),u.strike!=Strike::thrust &&
                           (managed?u.arms.weapon==Resource::Sword:u.kind!=Worker)});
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
    if(!managed||v.kind!=Ram)side.population-=population(v.kind);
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
    if(!bandit(v.owner)&&(side.warning<0||side.warning+tickRate*11<tick||v.kind==Town)&&
       (!managed||(!v.armedThreat()&&!v.recon)||nearTown(v.owner,v.p))){
      if(side.warning+tickRate*7<tick)notify(v.owner,"Under attack",v.p);
      side.warning=tick;side.alarm=v.p;
    }
    if(v.hp<=amount){
      kill(v,h.from,h.sever);
      if(host&&bandit(a.owner)&&a.alive()&&v.load)host->outlawLoot(a,v);
    }
    else{
      v.hp-=amount;
      if(mobile(v.kind)&&v.kind!=Ram&&v.kind!=Trader){
        v.stagger=tick;
        if(host&&v.kind==Worker&&!bandit(v.owner))host->retaliate(v,a);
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
  for(int i=0;i<players;++i)if(ledBands[i]&&sides[players+i].population>0){
    if(team!=-1)contested=true;
    team=bandVictory(i);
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
      const auto& town=host->towns[player];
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
