#include "actors.hpp"
#include "base/parallel.hpp"
#include "combat_visibility.hpp"
#include "loadouts.hpp"
#include "town/ledger.hpp"
#include "people/combat_pose.hpp"
#include "people/rowing.hpp"
#include <cstring>
namespace battle::rts {
using enum Kind;
namespace {
Basis ground(Point p,float angle=0){
  return shift({p.x,heightAt(p.x,p.z),p.z})*yaw(angle);
}
// Only visible residents can influence a pose. The fixed-tick hit is
// independent of either player's camera and all presentation smoothing.
float swingRoom(const World& w,const Object& o,Basis root,float a,const Motion& u,
                const Screen& screen,std::span<const int> controlled){
  const Point at{root.p.x,root.p.z}, front{root.z.x,root.z.z};
  float room=3.f;
  for(int id:controlled){
    const auto& v=w.objects[id];
    if(!v.active()||!w.enemy(o.owner,v.owner))continue;
    const Point d=v.prev+(v.p-v.prev)*a-at;
    const float along=dot(d,front);
    if(along<=0.f||d.sq()>2.8f*2.8f)continue;
    const float range=std::sqrt(d.sq());
    const float alignment=ease((along/range-.42f)/.46f);
    float clearance=.203f;
    if(w.managed?v.shield():v.kind==Guard||v.kind==Spear||v.kind==Champion){
      const float facing=-dot(d,drive::forward(v.angle))/range;
      const float raised=v.stance==Stance::Guard||v.stance==Stance::Bash?1.f:0.f;
      const float cover=id==screen.subject?screen.brace:raised;
      // Keep the deflection through the rebound if the player lets
      // go immediately after a parry. Both views use the host event.
      const float deflect=1.f-ease((w.tick-1+a-v.parrying-2.f)/4.f);
      // A lowered shield still projects beyond the body. A backhand
      // meets the near rim of the convex board.
      const float rim=o.strike==Strike::left?wave(u.phase,.28f,contact,.86f):0.f;
      const float board=.148f+(.126f-.073f*rim)*std::max(deflect,cover);
      clearance+=board*ease((facing-.19f)/.59f);
    }
    const float gap=std::max(.47f,(range-clearance*people::bodyScale(v.appearance))/u.scale());
    room=std::min(room,std::lerp(2.6f,gap,alignment));
  }
  return room;
}
bool inFrame(const Screen& s,Point p,float margin){
  if(s.subject)return s.inSight(p,margin);
  Point q=s.project(p);
  float pad=margin*s.h/s.cam.view_height;
  return q.x>=-pad && q.z>=-pad && q.x<=s.w+pad && q.z<=s.h+pad;
}
}
Actors::Actors(const std::filesystem::path& file,bool hardware,bool settlement):
  samples(hardware?2:0),art(file,settlement?std::initializer_list<const char*>{"company","equipment","atelier","settlement","grips"}:
                           std::initializer_list<const char*>{"company","equipment","atelier"}),characters(art),skin(art){}
void Actors::reset(){rigs.clear();}
void Actors::add(uint32_t part,Basis b,V colour){
  auto& p=pieces.emplace_back();
  p.joint=part;
  p.tint[0]=colour.x;p.tint[1]=colour.y;p.tint[2]=colour.z;
  writePose(p.transform,b);
}
void Actors::human(const World& w,const Object& o,float a,float time,Basis root,const Screen& screen,bool own,const Arms* drill,
                   iso_crowd_instance& pose,std::vector<iso_crowd_piece>& parts){
  auto& saved=rigs[o.id];
  auto& u=saved.u;
  if(saved.tick<0)saved.person=people::Person::generate(w.personSeed(o.id));
  saved.person.fit(u);
  u.travel=o.lastStride.between(o.stride,a);
  u.running=u.travel.amount*(.36f+.64f*u.travel.run);
  if(o.kind==Trader)u.gait=o.wheel-(1-a)*distance(o.p,o.prev)/(.36f*u.scale());
  u.sampledPhase=true;
  u.planted=w.managed?o.bow():o.kind==Bowman;
  u.side=o.owner;u.strike=o.strike;
  const bool finishingThrow=o.swing>=0&&o.loosedStone;
  const bool flock=o.order.task==Task::Tend;
  const bool sow=o.order.task==Task::Sow;
  const bool job=o.order.task==Task::Build || o.order.task==Task::Gather;
  const bool station=o.controlled()&&o.stance==Stance::Work&&o.order.task==Task::Garrison;
  const Kind target=(job||station) && w.valid(o.order.target)?w.objects[o.order.target].kind:Kind::Count;
  if(target==Tree)u.targetDistance=std::sqrt((o.p-w.objects[o.order.target].p).sq())/u.scale();
  const bool close=flock||(w.valid(o.order.target)&&distance(o.p,w.objects[o.order.target].p)<
                   w.objects[o.order.target].radius()+1.8f);
  const bool working=(job||flock||sow||station)&&close&&o.velocity.sq()<.01f&&o.alive()&&
                     (!o.controlled()||o.stance==Stance::Work);
  const bool combat=o.stance==Stance::Guard||o.stance==Stance::WindUp||o.stance==Stance::LetDown||striking(o.stance);
  const bool armed=o.controlled()&&!working&&!o.load&&(o.kind!=Worker||combat);
  auto role=w.managed&&military(o.kind)?Worker:o.kind;
  const bool fighting=combat||o.swing>=0||o.enemy||o.order.task==Task::Attack;
  auto kit=loadout(role,w.faction(o.owner),o.id,target,working,o.load>0,
                   w.managed?fighting:armed||o.swing>=0);
  if(w.managed){
    // A controlled station worker stays visible at the counter. Both the
    // public rig and the view arms sample the host's acknowledged shift.
    if(working&&o.order.task==Task::Build&&target==Farm){
      kit.gear={people::Weapon::Hammer};
      kit.action=people::Action::Build;
    }else if(station&&working){
      using namespace people;
      if(target==Tailor||target==Tannery){
        kit.gear={Weapon::Shears};
        kit.action=Action::Shear;
      }else if(target==Town||target==Weaver){
        kit.gear={};
        kit.action=Action::Harvest;
      }
    }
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
    const bool practice=drill&&station&&working;
    Arms issued=practice?*drill:o.arms;
    if(finishingThrow)issued.weapon=Resource::Pebble;
    bool ready=o.kind!=Trader&&(o.armedThreat()||issued.weapon!=Resource::Count);
    const bool handsFree=!onShift&&!o.load&&o.kind!=Trader;
    wear(kit,o,w.faction(o.owner),issued,practice||fighting||(ready&&handsFree));
    u.planted=kit.gear.weapon==people::Weapon::Bow;
  }
  const bool cart=kit.action==people::Action::Push;
  if(kit.action==people::Action::Haul||(cart&&own&&o.load)){
    switch(o.cargo){
      case Resource::Wheat:case Resource::Barley:case Resource::Peas:
        kit.gear.cargo=people::Cargo::Grain;break;
      case Resource::Gold:case Resource::Sword:case Resource::WarSpear:case Resource::Bow:case Resource::Shield:
      case Resource::HideCoat:case Resource::Gambeson:case Resource::Mail:case Resource::Plate:
      case Resource::Leather:case Resource::Hide:case Resource::Cloth:case Resource::Dye:
        if(!cart)kit.gear.cargo=o.cargo==Resource::Gold?people::Cargo::Gold:
          armament(o.cargo)?people::Cargo::Stone:people::Cargo::Grain;
        break;
      case Resource::Wool:kit.gear.cargo=people::Cargo::Wool;break;
      case Resource::Wood:kit.gear.cargo=people::Cargo::Logs;break;
      case Resource::Stone:kit.gear.cargo=people::Cargo::Stone;break;
      case Resource::Ore:kit.gear.cargo=people::Cargo::Gold;break;
      default:kit.gear.cargo=people::Cargo::Fruit;break;
    }
  }

  const float animTick=o.alive()?float(w.tick-1)+a:float(o.killed);
  u.loosedStone=finishingThrow&&animTick>=o.swing+contactTick(o);
  u.phase=actionPhase(o,animTick);
  if(o.alive()){
    const auto grip=kit.grip();
    // Only player-driven cuts need the whole visible set. All other actors
    // test at most four controlled opponents, including in large battles.
    const auto& targets=o.controlled()?visible:controlled;
    u.swingRoom=(grip==Grip::BattleAxe||grip==Grip::Sword)&&!targets.empty()
      ?swingRoom(w,o,root,a,u,screen,targets):3.f;
  }
  u.burden=kit.burden();
  u.drawLimit=o.stance==Stance::Loose?(contact-.028f)*o.preparation/drive::drawTicks:1.f;
  u.aimPitch=o.controlled()?o.lookPitch:0.f;
  if(w.managed&&o.bow()&&!o.controlled()&&o.swing>=0){
    if(o.strike==Strike::overhead)u.aimPitch=pi*.25f;
    else if(o.order.task==Task::Attack&&w.valid(o.order.target)&&w.objects[o.order.target].lowTarget()){
      // Only a visible focus order provides a target during the draw.
      Missile path{};
      path.a=o.p;
      path.b=w.objects[o.order.target].p;
      path.low=true;
      path.aimAtGroundPoint();
      float length=distance(path.a,path.b);
      float duration=std::max(3,int(length*tickRate/24))*tickSeconds;
      float vertical=path.endHeight-path.startHeight+Missile::arc(duration);
      u.aimPitch=std::clamp(std::atan2(vertical,length),-.8f,.22f);
    }
  }
  u.highGuard=raisedGuard(o,animTick);
  if(sow&&!working)u.phase=0.f;
  if(working&&o.swing<0)u.phase=o.controlled()?cycle(kit.action,std::max(0.f,animTick-o.stanceSince)*tickSeconds,0):cycle(kit.action,time,u.seed);
  u.hp=o.hp*100/o.maxHp;
  u.selected=selected[o.id]!=0 && o.alive();
  u.severed=o.lost;u.impact=o.impact;
  u.checked=o.checked;
  u.block=u.checked?std::max(0.f,.224f-(u.phase-contact)*.82f):0;
  u.flinch=std::max(0.f,.29f-(animTick-o.stagger)*tickSeconds);
  u.parry=std::clamp(.253f+(o.parrying-animTick)*tickSeconds,0.f,.419f);
  if(o.stance==Stance::Guard||o.stance==Stance::Bash)u.parry=.244f;
  u.death=o.alive()?0.f:std::max(0.f,(float(w.tick-1)+a-o.killed)*tickSeconds);
  if(saved.tick!=w.tick){
    // Integrate the stance model at 60 Hz, preserving the two endpoints of
    // the current strategy tick for arbitrary display refresh rates.
    u.velocity=(o.p-o.prev)*float(tickRate);
    const int skipped=w.tick-saved.tick-1;
    const bool reset=saved.tick<0||skipped<0||skipped>5||
                     (o.prev-u.p).sq()>sq(.6f+.37f*std::max(0,skipped));
    const bool worker=o.kind==Worker||o.kind==Trader;
    if(reset){
      u.p=o.prev;u.facing=o.lastAngle;
      u.lead=u.seed>.5f;
      stepFeet(u,true,worker);
    }else if(skipped&&o.alive()){
      // At 4x there are 80 server ticks per second. Carry a planted foot
      // across short gaps between draws without resetting the step cycle.
      const Point start=u.p,velocity=u.velocity;
      const float angle=u.facing;
      u.velocity=(o.prev-start)*(float(tickRate)/skipped);
      for(int j=1;j<=3*skipped;++j){
        const float progress=j/(3.f*skipped);
        u.p=start+(o.prev-start)*progress;
        u.facing=angle+wrap(o.lastAngle-angle)*progress;
        stepFeet(u,false,worker);
      }
      u.velocity=velocity;
    }
    auto old=u.feet;
    if(o.alive()||saved.tick<0){
      for(int j=1;j<=3;j++){
        u.p=o.prev+(o.p-o.prev)*(j/3.f);u.facing=o.lastAngle+wrap(o.angle-o.lastAngle)*(j/3.f);
        stepFeet(u,false,worker);
      }
    }
    for(int k=0;k<2;k++){
      u.feet[k].previous=old[k].at;u.feet[k].lastLift=old[k].lift;u.feet[k].lastTurn=old[k].turn;
    }
    saved.tick=w.tick;
  }
  u.p=o.p;u.previous=o.prev;u.facing=o.angle;u.lastFacing=o.lastAngle;
  V dye=dyes[o.owner]*(.794f+.321f*u.seed);
  bool rider=o.id==screen.subject&&!screen.external;
  if(rider)subject={poses.size()-1,parts.size()};
  characters.compose(saved.person,kit,u,root,a,time,o.id,dye,pose,parts);
  if(rider){
    subject.hands=parts.size();
    if(o.inside){subject.sheltered=true;subject.last=subject.hands;return;}
    const auto& eye=screen.lens;
    people::ViewArms view;
    view.skin=&skin;
    view.eye=shift({float(eye.eye[0]),float(eye.eye[1]),float(eye.eye[2])})*yaw(eye.yaw)*pitch(-eye.pitch+1.42f*screen.lowerHands);
    view.sway=screen.sway;
    view.dash=screen.dash;
    view.brace=screen.brace;
    view.bash=o.stance==Stance::Bash?wave(u.phase,0,contact,1):0;
    view.recoil=wave(u.flinch,.01f,.214f,.29f);
    // Match the mouse on the current display frame. The cart is on the
    // ground and turns with its driver, independent of camera elevation.
    root=shift(root.p)*yaw(eye.yaw);
    Motion arms=u;
    arms.gait=u.travel.phase*2*pi;
    characters.compose(saved.person,kit,arms,root,a,time,o.id,dye,poses.emplace_back(),parts,&view);
    subject.last=parts.size();
  }

}

Basis Actors::skiffOar(int side,float phase,bool rowing){
  return people::Rowing::stroke(phase,rowing).oar(side);
}

void Actors::drawRower(const Object& o,Basis boat,float phase,bool rowing){
  const auto stroke=people::Rowing::stroke(phase,rowing);
  const auto person=people::Person::generate(o.appearance);
  Motion motion;
  person.fit(motion);
  motion.hp=100*o.hp/o.maxHp;
  people::Loadout kit;
  kit.clothes.outfit=o.outfit;
  kit.clothes.belt=true;
  characters.compose(person,kit,motion,boat,1,0,o.id,dyes[o.owner],poses.emplace_back(),
                     pieces,nullptr,&stroke);
  add(art.id("skiff-left"),boat*stroke.oar(-1));
  add(art.id("skiff-right"),boat*stroke.oar(1));
}

void Actors::flight(Basis launch,V end,float duration,float progress,float stature,bool tower){
  V start=launch.at({0,Missile::towerHeight,0});
  if(!tower){
    // Arrow meshes pivot at the point. Start at the tip of the nocked
    // shaft and align the head with the tangent of the ballistic arc.
    auto pose=people::drawPose(contact,0,0);
    V tip=pose.nock*stature+(pose.bow-pose.nock).unit()*.731f;
    start=launch.at(tip);
  }
  V offset=end-start;
  float arc=Missile::arc(duration);
  V position=start+offset*progress;
  position.y+=arc*progress*(1-progress);
  V tangent=offset+V{0,arc*(1-2*progress),0};
  float horizontal=std::sqrt(tangent.x*tangent.x+tangent.z*tangent.z);
  Basis m=shift(position)*yaw(std::atan2(tangent.x,tangent.z))*pitch(std::atan2(horizontal,tangent.y));
  add(art.id("arrow"),m);
}

void Actors::effects(const World& w,int local,float now,const Screen& screen){
  float ppm=screen.h/screen.cam.view_height;
  const CombatVisibility combat{w,local};
  for(const auto& shot:w.missiles){
    if(now*tickRate<shot.start||!combat.visible(shot))continue;
    float t=std::clamp((now*tickRate-shot.start)/(shot.arrive-shot.start),0.f,1.f);
    Point delta=shot.b-shot.a;
    if(!inFrame(screen,shot.a+delta*t,6))continue;
    if(w.managed||shot.draw>0||shot.stone){
      auto path=shot;
      // The guest receives the release and destination, never the victim.
      // Reconstruct the same trajectory used for swept cover on the host.
      if(!shot.draw)path.aimAtGroundPoint();
      const float vertical=path.endHeight-path.startHeight+path.bowArc()*(1-2*t);
      Point p=shot.a+delta*t;
      auto at=shift({p.x,path.bowHeight(t),p.z})*yaw(std::atan2(delta.x,delta.z))*
        pitch(std::atan2(std::sqrt(delta.sq()),vertical));
      if(shot.stone){
        if(art.has("thrown-stone"))add(art.id("thrown-stone"),at*pitch(t*11.f));
      }else add(art.id("arrow"),at);
      continue;
    }
    Basis launch=ground(shot.a,std::atan2(delta.x,delta.z));
    V end={shot.b.x,heightAt(shot.b.x,shot.b.z)+1.f,shot.b.z};
    Motion m;
    people::Person::generate(w.personSeed(shot.from)).fit(m);
    flight(launch,end,(shot.arrive-shot.start)*tickSeconds,t,m.scale(),shot.tower);
  }
  for(const auto& a:w.shafts){
    if(!combat.visible(a)||!inFrame(screen,a.p,1.3f))continue;
    const float age=now-a.tick*tickSeconds;
    if(age<0)continue;
    // Rotate around the lodged point. The tail flexes briefly on impact.
    const float flex=.044f*std::exp(-age*13.f)*std::sin(age*71.f);
    const float penetration=a.surface&&fortification(w.objects[a.surface].kind)?.117f:.043f;
    auto m=shift({a.p.x,a.height,a.p.z})*yaw(a.yaw)*pitch(.5f*pi-a.pitch+flex);
    add(art.id("arrow"),m*shift({0,penetration,0}));
  }
  for(auto& fx:w.effects){
    if(!combat.visible(fx)||!inFrame(screen,fx.p,5))continue;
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
iso_crowd Actors::draw(const World& w,int local,float alpha,const Screen& screen,
                       std::span<const int> selection,const TownView* home){
  begin();
  subject={};
  controlled.clear();
  for(int id:w.actors){
    const auto &o=w.objects[id];
    if(o.controlled()&&o.active()&&w.visible(local,o))controlled.push_back(id);
  }
  rigs.resize(w.objects.size());selected.assign(w.objects.size(),0);
  for(int id:selection)if(w.valid(id))selected[id]=1;
  const float time=std::max(0.f,(w.tick-1+alpha)*tickSeconds);
  visible.clear();
  auto gather=[&](int id){
    const auto& o=w.objects[id];
    if(id==screen.subject&&o.owner==local){visible.push_back(id);return;}
    if(mobile(o.kind)&&o.kind!=Ram&&w.visible(local,o)&&inFrame(screen,o.p,5.f))visible.push_back(id);
  };
  for(int id:w.actors)if(w.valid(id))gather(id);
  for(int id:w.remains)gather(id);
  // Only the controlling player has the station receipt. A trainee's
  // reserved gear is not a combat weapon until training is complete.
  const auto* student=home&&screen.subject?home->find(screen.subject):nullptr;
  const Arms* practice=student&&student->agreement.training()?&student->agreement.issue.pieces:nullptr;
  auto submit=[&](int id,iso_crowd_instance& pose,std::vector<iso_crowd_piece>& parts){
    const auto& o=w.objects[id];
    auto frame=ground(o.prev+(o.p-o.prev)*alpha,o.lastAngle+wrap(o.angle-o.lastAngle)*alpha);
    human(w,o,alpha,time,frame,screen,o.owner==local,o.id==screen.subject?practice:nullptr,pose,parts);
  };
  // Live actors and remains have distinct IDs. Each worker updates only its
  // own rigs and output slots. Merge attachments in the original draw order.
  // The eye-level rig adds an extra pose and uses a single wrist skin.
  constexpr size_t group=32;
  if(screen.subject||visible.size()<3*group){
    for(int id:visible)submit(id,poses.emplace_back(),pieces);
  }else{
    poses.resize(visible.size());
    const auto count=(visible.size()+group-1)/group;
    if(batches.size()<count)batches.resize(count);
    std::span work(batches.data(),count);
    game::inParallel(work, [&](Batch& batch){
      batch.parts.clear();
      batch.failure=nullptr;
      const auto first=(&batch-work.data())*group;
      const auto end=std::min(first+group,visible.size());
      try{
        for(size_t i=first;i<end;++i)submit(visible[i],poses[i],batch.parts);
      }catch(...){
        batch.failure=std::current_exception();
      }
    });
    for(auto& batch:work){
      if(batch.failure)std::rethrow_exception(batch.failure);
      pieces.insert(pieces.end(),batch.parts.begin(),batch.parts.end());
    }
  }
  effects(w,local,time,screen);
  return finish();
}
void Actors::perspective(Screen& screen,iso_frame& frame){
  frame.perspective=nullptr;
  if(!screen.subject)return;
  if(screen.external){
    screen.lens.instance_visibility=nullptr;
    screen.lens.piece_visibility=nullptr;
    screen.lens.foreground=nullptr;
    frame.perspective=&screen.lens;
    return;
  }
  if(subject.body>=poses.size()||(!subject.sheltered&&subject.body+1>=poses.size()))
    throw std::runtime_error("Missing eye-level character");
  instanceMask.assign(poses.size(),ISO_PRIMARY|ISO_INDIRECT);
  pieceMask.assign(pieces.size(),ISO_PRIMARY|ISO_INDIRECT);
  // A real perspective frame needs the local rig even in an empty street.
  // At rest hide the body from direct and indirect rays and omit the hands.
  instanceMask[subject.body]=subject.sheltered?0:ISO_INDIRECT;
  std::fill(pieceMask.begin()+subject.first,pieceMask.begin()+subject.hands,
            uint8_t(subject.sheltered?0:ISO_INDIRECT));
  if(!subject.sheltered){
    instanceMask[subject.body+1]=ISO_PRIMARY|ISO_FOREGROUND;
    std::fill(pieceMask.begin()+subject.hands,pieceMask.begin()+subject.last,uint8_t(ISO_PRIMARY|ISO_FOREGROUND));
  }
  screen.lens.instance_visibility=instanceMask.data();
  screen.lens.piece_visibility=pieceMask.data();
  screen.lens.foreground=subject.sheltered?nullptr:skin.mesh();
  frame.perspective=&screen.lens;
}
iso_crowd Actors::finish()const{
  auto& mesh=art.mesh;
  return {sizeof(iso_crowd),mesh.vertices.data(),uint32_t(mesh.vertices.size()),mesh.indices.data(),
          uint32_t(mesh.indices.size()),poses.data(),uint32_t(poses.size()),samples,pieces.data(),
          uint32_t(pieces.size()),sizeof(iso_crowd_vertex),art.revision};
}
} // namespace battle::rts
