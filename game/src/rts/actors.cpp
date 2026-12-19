#include "actors.hpp"
#include "loadouts.hpp"
#include "people/combat_pose.hpp"
#include <cstring>
namespace battle::rts {
using enum Kind;
namespace {
Basis ground(Point p,float angle=0){
  return shift({p.x,heightAt(p.x,p.z),p.z})*yaw(angle);
}
bool inFrame(const Screen& s,Point p,float margin){
  Point q=s.project(p);
  float pad=margin*s.h/s.cam.view_height;
  return q.x>=-pad && q.z>=-pad && q.x<=s.w+pad && q.z<=s.h+pad;
}
}
Actors::Actors(const std::filesystem::path& file,bool hardware,bool settlement):
  samples(hardware?2:0),art(file,settlement?std::initializer_list<const char*>{"company","equipment","atelier","settlement"}:
                           std::initializer_list<const char*>{"company","equipment","atelier"}),characters(art){}
void Actors::reset(){rigs.clear();}
void Actors::add(uint32_t part,Basis b,V colour){
  auto& p=pieces.emplace_back();
  p.joint=part;
  p.tint[0]=colour.x;p.tint[1]=colour.y;p.tint[2]=colour.z;
  writePose(p.transform,b);
}
void Actors::human(const World& w,const Object& o,float a,float time,Basis root){
  auto& saved=rigs[o.id];
  auto& u=saved.u;
  if(saved.tick<0)saved.person=people::Person::generate(o.id+w.config.seed);
  saved.person.fit(u);
  if(o.kind==Trader && saved.tick!=w.tick)
    u.gait=std::fmod(u.gait+std::sqrt((o.p-o.prev).sq())/(.36f*u.scale()),2*pi);
  u.sampledPhase=true;
  u.planted=o.kind==Bowman;
  u.side=o.owner;u.strike=o.strike;
  const bool flock=o.order.task==Task::Tend;
  const bool sow=o.order.task==Task::Sow;
  const bool job=o.order.task==Task::Build || o.order.task==Task::Gather;
  const Kind target=job && w.valid(o.order.target)?w.objects[o.order.target].kind:Kind::Count;
  if(target==Tree)u.targetDistance=std::sqrt((o.p-w.objects[o.order.target].p).sq())/u.scale();
  const bool working=(job||flock||sow)&&o.velocity.sq()<.01f&&o.alive();
  auto kit=loadout(o.kind,w.config.slots[o.owner].faction,o.id,target,working,o.load>0,o.swing>=0);
  if(w.managed&&(o.kind==Worker||o.kind==Trader)){
    kit.clothes.outfit=o.outfit;
    kit.clothes.head=people::Headwear::None;
    bool heavy=kit.action==people::Action::Mine||kit.action==people::Action::Build||kit.action==people::Action::Fell;
    bool onShift=job||flock||sow||o.order.task==Task::Deposit||
      (o.order.task==Task::Garrison&&w.valid(o.order.target)&&!residence(w.objects[o.order.target].kind));
    kit.clothes.coat=onShift&&o.kind==Worker?people::Coat::Apron:people::Coat::None;
    kit.clothes.gloves=heavy?people::Gloves::Leather:people::Gloves::None;
    if(sow){
      kit.gear={};kit.gear.cargo=people::Cargo::Seeds;kit.action=people::Action::Sow;
    }else if(target==Farm&&o.order.task==Task::Gather&&
      w.objects[o.order.target].field.planted!=Resource::Peas&&(working||!o.load)){
      kit.gear.weapon=people::Weapon::Sickle;
      kit.action=working?people::Action::Reap:people::Action::Ready;
    }
    if(flock&&!o.load){
      kit.gear.weapon=people::Weapon::Shears;
      kit.action=working?people::Action::Shear:people::Action::Ready;
    }
  }
  if(kit.action==people::Action::Haul){
    switch(o.cargo){
      case Resource::Wheat:case Resource::Barley:case Resource::Peas:
      case Resource::Leather:case Resource::Hide:case Resource::Cloth:case Resource::Dye:
        kit.gear.cargo=people::Cargo::Grain;break;
      case Resource::Wool:kit.gear.cargo=people::Cargo::Wool;break;
      case Resource::Wood:kit.gear.cargo=people::Cargo::Logs;break;
      case Resource::Stone:case Resource::Kit:kit.gear.cargo=people::Cargo::Stone;break;
      case Resource::Ore:case Resource::Gold:kit.gear.cargo=people::Cargo::Gold;break;
      default:kit.gear.cargo=people::Cargo::Fruit;break;
    }
  }
  u.burden=kit.burden();
  float animTick=o.alive()?float(w.tick-1)+a:float(o.killed);
  u.phase=o.swing<0?1.f:std::clamp((animTick-o.swing)/spec(o.kind).cooldown,0.f,1.f);
  // The host commits contact on an integer strategy tick. Put the
  // animation's impact key at that exact time even for odd cooldowns.
  if(o.swing>=0){
    float span=float(spec(o.kind).cooldown),hit=float(int(span*contact));
    float elapsed=std::clamp(animTick-o.swing,0.f,span);
    if(hit>0&&hit<span)u.phase=elapsed<=hit?contact*elapsed/hit:
      contact+(1-contact)*(elapsed-hit)/(span-hit);
  }
  if(sow&&!working)u.phase=0.f;
  if(working&&o.swing<0)u.phase=cycle(kit.action,time,u.seed);
  u.hp=o.hp*100/o.maxHp;
  u.selected=selected[o.id]!=0 && o.alive();
  u.severed=o.lost;u.impact=o.impact;
  u.checked=o.checked;
  u.block=u.checked?std::max(0.f,.224f-(u.phase-contact)*.82f):0;
  u.flinch=std::max(0.f,.29f-(animTick-o.stagger)*tickSeconds);
  u.parry=std::clamp(.253f+(o.parrying-animTick)*tickSeconds,0.f,.419f);
  u.death=o.alive()?0.f:std::max(0.f,(float(w.tick-1)+a-o.killed)*tickSeconds);
  if(saved.tick!=w.tick){
    // Integrate the stance model at 60 Hz, preserving the two endpoints of
    // the current strategy tick for arbitrary display refresh rates.
    u.velocity=(o.p-o.prev)*float(tickRate);
    bool reset=saved.tick<0||saved.tick+1!=w.tick;
    if(reset){
      u.p=o.prev;u.facing=o.lastAngle;
      u.lead=u.seed>.5f;
      stepFeet(u,true,o.kind==Worker||o.kind==Trader);
    }
    auto old=u.feet;
    if(o.alive()||saved.tick<0){
      for(int j=1;j<=3;j++){
        u.p=o.prev+(o.p-o.prev)*(j/3.f);u.facing=o.lastAngle+wrap(o.angle-o.lastAngle)*(j/3.f);
        u.running+=(std::min(1.f,std::sqrt(u.velocity.sq())*.3f)-u.running)*.23f;
        stepFeet(u,false,o.kind==Worker||o.kind==Trader);
      }
    }
    for(int k=0;k<2;k++){
      u.feet[k].previous=old[k].at;u.feet[k].lastLift=old[k].lift;u.feet[k].lastTurn=old[k].turn;
    }
    saved.tick=w.tick;
  }
  u.p=o.p;u.previous=o.prev;u.facing=o.angle;u.lastFacing=o.lastAngle;
  V dye=colours[o.owner]*(.794f+.321f*u.seed);
  characters.compose(saved.person,kit,u,root,a,time,o.id,dye,poses.emplace_back(),pieces);

}

void Actors::flight(Basis launch,V end,float duration,float progress,float stature,bool tower){
  V start=launch.at({0,4.87f,0});
  if(!tower){
    // Arrow meshes pivot at the point. Start at the tip of the nocked
    // shaft and align the head with the tangent of the ballistic arc.
    auto pose=people::drawPose(contact,0,0);
    V tip=pose.nock*stature+(pose.bow-pose.nock).unit()*.731f;
    start=launch.at(tip);
  }
  V offset=end-start;
  float arc=std::min(std::sqrt(offset.dot(offset))*.12f,4.905f*duration*duration);
  V position=start+offset*progress;
  position.y+=arc*progress*(1-progress);
  V tangent=offset+V{0,arc*(1-2*progress),0};
  float horizontal=std::sqrt(tangent.x*tangent.x+tangent.z*tangent.z);
  Basis m=shift(position)*yaw(std::atan2(tangent.x,tangent.z))*pitch(std::atan2(horizontal,tangent.y));
  add(art.id("arrow"),m);
}

void Actors::effects(const World& w,int local,float now,const Screen& screen){
  float ppm=screen.h/screen.cam.view_height;
  for(const auto& shot:w.missiles){
    if(now*tickRate<shot.start)continue;
    float t=std::clamp((now*tickRate-shot.start)/(shot.arrive-shot.start),0.f,1.f);
    Point delta=shot.b-shot.a;
    if(!inFrame(screen,shot.a+delta*t,6))continue;
    Basis launch=ground(shot.a,std::atan2(delta.x,delta.z));
    V end={shot.b.x,heightAt(shot.b.x,shot.b.z)+1.f,shot.b.z};
    Motion m;
    people::Person::generate(shot.from+w.config.seed).fit(m);
    flight(launch,end,(shot.arrive-shot.start)*tickSeconds,t,m.scale(),shot.tower);
  }
  for(auto& fx:w.effects){
    if(!inFrame(screen,fx.p,5)||(!w.finished()&&!w.sight[local].at(fx.p)))continue;
    float age=now-fx.tick*tickSeconds;
    if(age<0)continue;
    bool dead=fx.type==Effect::Fatal;
    if(!dead&&fx.type!=Effect::Wound)continue;
    if(dead){
      float r=.319f*ease(age/1.11f);
      if(r>.001f)add(17,scaled(ground(fx.p,random(fx.seed)*pi)*shift({0,.016f,0}),r,.03f,r*1.512f));
    }
    if(age>1 || !samples)continue;
    int amount=ppm>75?(dead?43:21):6;
    for(int k=0;k<amount;k++){
      uint32_t seed=fx.seed+1181*k;
      auto v=fx.dir*(.34f+random(seed)*3.141f)+right(fx.dir)*((random(seed+77)-.5f)*2.894f);
      float t=age-.074f*random(seed+3);
      if(t<0)continue;
      Point at=fx.p+v*t;
      auto m=ground(at);
      m.p.y+=(fx.value>0&&fx.value<9?.43f:1.234f)+t*(random(seed+44)*3-1.2f)-4.905f*t*t;
      if(m.p.y<heightAt(at.x,at.z))continue;
      float r=.007f+random(seed+112)*.016f;
      add(16,scaled(m*pitch(t*9),r,r*2.03f,r));
    }
  }
}
iso_crowd Actors::draw(const World& w,int local,float alpha,const Screen& screen,std::span<const int> selection){
  begin();
  rigs.resize(w.objects.size());selected.assign(w.objects.size(),0);
  for(int id:selection)if(w.valid(id))selected[id]=1;
  const float time=std::max(0.f,(w.tick-1+alpha)*tickSeconds);
  auto submit=[&](int id){
    const auto& o=w.objects[id];
    if(!mobile(o.kind)||o.kind==Ram||!inFrame(screen,o.p,5.f)||!w.visible(local,o))return;
    auto frame=ground(o.prev+(o.p-o.prev)*alpha,o.lastAngle+wrap(o.angle-o.lastAngle)*alpha);
    human(w,o,alpha,time,frame);
  };
  for(int id:w.actors)if(w.valid(id))submit(id);
  for(int id:w.remains)submit(id);
  effects(w,local,time,screen);
  return finish();
}
iso_crowd Actors::finish()const{
  auto& mesh=art.mesh;
  return {sizeof(iso_crowd),mesh.vertices.data(),uint32_t(mesh.vertices.size()),mesh.indices.data(),
          uint32_t(mesh.indices.size()),poses.data(),uint32_t(poses.size()),samples,pieces.data(),
          uint32_t(pieces.size()),sizeof(iso_crowd_vertex),art.revision};
}
} // namespace battle::rts
