#include "animation.hpp"
#include "stride.hpp"
#include "work.hpp"
#include "fall.hpp"
#include "combat_pose.hpp"
#include "improvised.hpp"
#include "body.hpp"
#include "field.hpp"
#include "kinematics.hpp"
namespace battle {
void animate(const Motion& u, iso_crowd_instance& out, float alpha, float time, int id, Grip grip) {
  Point p = u.previous + (u.p - u.previous) * alpha;
  float heading = u.lastFacing + wrap(u.facing - u.lastFacing) * alpha;
  float floor = heightAt(p.x, p.z);
  out = {};
  out.foot[0]=p.x;
  out.foot[1]=floor;
  out.foot[2]=p.z;
  out.selection=u.selected?1.f:0.f;
  const float style=random(id+195);
  const float build=random(id+282);
  constexpr int helm=int(Joint::Head),board=int(Joint::OffHand),blade=int(Joint::MainHand);
  V colour=(u.side?V{.234f,.023f,.012f}:V{.023f,.062f,.144f})*(.72f+.55f*build);
  if(u.wing==0)colour=colour*.79f;
  if(u.wing==2)colour=colour+V{.018f,.009f,.006f};
  out.tint[0] = colour.x;
  out.tint[1] = colour.y;
  out.tint[2] = colour.z;
  out.seed = u.seed;
  out.weather_amount = (1.f - .01f * u.hp) * .89f;
  out.weather_colour[0] = .137f;
  out.weather_colour[1] = .0027f;
  out.weather_colour[2] = .003f;
  const float rewind=step*(1-alpha);
  const float t=std::max(0.f,u.death-rewind);
  const float size=u.scale();
  const float width=.915f+.167f*build;
  const people::FallPose fall(u,t,heading,id);
  Basis root=yaw(heading);
  if(t>0){
    // Match the resting plane to the local ground gradient.
    auto slope=[&](V axis){
      return heightAt(p.x+.5f*axis.x,p.z+.5f*axis.z)-heightAt(p.x-.5f*axis.x,p.z-.5f*axis.z);
    };
    root=root*roll(fall.weight*slope(root.x))*pitch(-fall.weight*slope(root.z));
  }
  root=scaled(root,size,size,size);
  root.p={p.x,floor-.95f*ease((t-20)/2),p.z};
  auto set=[&](int joint,Basis local){writePose(out.joints[joint],root*local);};
  const bool labour=grip>=Grip::Relaxed;
  const float phase=labour||u.sampledPhase?u.phase:std::max(0.f,u.phase-rewind/u.duration());
  const float run=u.running;
  const float travel=ease(u.travel.amount)*(1-ease(t/.24f));
  const auto cycle=travel>0?people::stridePose(u.travel,u.female):people::StridePose{};
  // Respiration, load transfer and attention have different rhythms. Only
  // the ribs rise on inhalation. Weight settles over a planted foot.
  float seconds=time-t, clock=seconds*(1.31f+.33f*build)+u.seed*26;
  float breath=std::sin(clock-.16f*std::cos(clock));
  float restWeight=(1-std::max(run,travel))*(1-ease(phase/.18f)+ease((phase-.79f)/.21f));
  float balance=std::sin(seconds*(.59f+.14f*style)+u.seed*13);
  float settle=restWeight*(.63f*balance+.37f*std::sin(.39f*seconds+style*31));
  float glance=std::fmod(seconds+u.seed*15.f,15.f);
  float attention=restWeight*(.25f*(ease((glance-2.f)/.61f)-ease((glance-3.9f)/.89f))
                   -.19f*(ease((glance-9.f)/.72f)-ease((glance-10.f)/.71f)));
  const bool stab=u.strike==Strike::thrust,high=u.strike==Strike::overhead;
  const float side=u.strike==Strike::left ? 1.f-2.f*u.highGuard : -1.f;
  const bool archery=grip==Grip::Bow,paired=grip==Grip::LongSpear,polearm=grip==Grip::Spear||paired;
  const bool tool=grip==Grip::Tool||grip==Grip::Pick||grip==Grip::Mallet;
  const bool axe=grip==Grip::BattleAxe;
  const auto draw=archery?people::drawPose(phase,0,0,u.drawLimit):people::DrawPose{};
  const float load=archery?0.f:wave(phase,0,.285f,.54f);
  const float drive=archery?0.f:wave(phase,.29f,.606f,.98f);
  const float rebound=u.checked?wave(phase,contact,.721f,1):0;
  const float recoil=wave(u.flinch+rewind,step,.188f,.29f);
  const float brace=wave(u.block+rewind,step,.145f,.22f);
  const float guard=wave(u.parry+rewind,step,.25f,.42f);
  // The moving boot swings from heel lift to toe clearance to heel strike.
  // Transform the planted world point back to each interpolated body frame.
  V feet[2];
  float turn[2],toe[2];
  const Basis inverse=yaw(-heading);
  const Point path=u.velocity.unit();
  const V pathAxis=u.velocity.sq()<.004f?V{0,0,1}:inverse.dir({path.x,0,path.z});
  for(int k=0;k<2;k++){
    float s=k?-1.f:1.f;
    auto& f=u.feet[k];
    Point at=f.previous+(f.at-f.previous)*alpha;
    float lift=f.lastLift+(f.lift-f.lastLift)*alpha;
    V delta=inverse.dir({at.x-p.x,lift+heightAt(at.x,at.z)-floor,at.z-p.z})*(1/size);
    if(delta.dot(delta)>2.1f)delta={.167f*s,0,.177f*s};
    feet[k]=delta+V{0,.099f,0};
    float swing=std::clamp(f.progress-rewind/f.duration,0.f,1.f);
    turn[k]=wrap(f.lastTurn+wrap(f.turn-f.lastTurn)*alpha-heading);
    toe[k]=(.17f+.44f*run)*wave(swing,0,.286f,.72f)-.146f*wave(swing,.64f,.83f,1);
    if(travel>0){
      V local=cycle.ankle[k];
      // Use travel direction for lateral steps, keeping the hips and
      // toes aimed at the opponent while backing away or sidestepping.
      const float lateral=std::clamp(local.z*pathAxis.x,-.093f,.264f);
      local.x+=std::max(-.046f,s*lateral)*s;
      local.z*=pathAxis.z;
      V offset=yaw(heading).dir(local)*size;
      local.y+=(heightAt(p.x+offset.x,p.z+offset.z)-floor)/size;
      feet[k]=feet[k]+(local-feet[k])*travel;
      toe[k]=std::lerp(toe[k],cycle.pitch[k],travel);
      turn[k]=std::lerp(turn[k],s*.042f,travel);
    }
  }
  float stride=std::clamp((feet[0].z-feet[1].z)*1.31f,-1.f,1.f)*run;
  float spring=std::max(feet[0].y,feet[1].y)-.099f;
  const float bounce=std::lerp(-.033f*run+.184f*spring,cycle.lift,travel);
  // Hips rotate before the shoulder, then the wrist and blade sweep across.
  float hipTwist=-.148f*(1-run)+side*(.195f*load-.235f*wave(phase,.23f,.526f,.846f))-.158f*stride;
  float twist=-.238f*(1-run)+.198f*stride+.011f*breath-.24f*guard+.235f*brace;
  twist+=side*(stab||high?.21f:std::lerp(.44f,.21f,u.highGuard))*load+(side>0?-.193f:.669f)*drive-.26f*rebound;
  twist+=(side>0?-.31f:.40f)*wave(phase,.536f,.721f,.992f)*(u.checked?.13f:1.f);
  if(archery){
    hipTwist=-.18f-.28f*draw.open;
    twist=-.36f-.63f*draw.open-.161f*draw.anchor-.063f*draw.release;
  }
  if(polearm){
    twist=-.34f-.23f*load+.48f*drive;
    hipTwist=-.16f-.14f*load+.24f*drive;
  }
  if(axe)twist=-.18f+(side>0?.31f:-.53f)*load+(side>0?-.36f:.63f)*drive;
  if(tool)twist=.17f*stride;
  if(grip==Grip::Cart)twist=.04f*stride;
  V hips={.024f*settle+.033f*drive-.036f*stride,.919f+bounce-.054f*load-.071f*drive-.047f*guard,
          .131f*drive-.045f*load-.061f*rebound-.073f*recoil-.052f*brace};
  if(archery)hips.z=-.018f*draw.open;
  if(polearm)hips.z+=.055f*drive;
  const bool civilian=people::improvised(grip);
  people::ImprovisedPose fight{};
  if(civilian){
    fight=people::improvisedPose(u,grip,phase,guard,0,bounce,stride,false);
    hips=fight.hips+V{.024f*settle-.036f*stride,.919f+bounce,-.073f*recoil-.052f*brace};
    hipTwist=fight.pelvis-.158f*stride;
    twist=fight.twist+.198f*stride+.011f*breath-.21f*brace;
  }
  people::WorkPose work;
  if(labour){
    work=people::workPose(grip,phase,bounce,stride,run,u.targetDistance);
    hipTwist=work.pelvis;twist=work.twist;
    hips={.028f*settle-.028f*stride,.919f+bounce-work.drop,work.shift};
  }
  // Keep task and grip constraints. Counter-rotation and weight transfer
  // come from the source gait except while a strike or draw takes priority.
  const float free=travel*(1-ease(4*(load+drive+guard+draw.open)));
  const float shoulders=free*(grip==Grip::Cart?.16f:grip>=Grip::Carry?.43f:1.f);
  hips.x=std::lerp(hips.x,cycle.shift,free);
  hipTwist=std::lerp(hipTwist,cycle.pelvis,free);
  twist=std::lerp(twist,cycle.twist,shoulders);
  // Limit extension at the planted leg without changing the stance point.
  for(int k=0;k<2;k++){
    V d=feet[k]-hips-V{k?-.099f:.099f,0,0};
    hips.y=std::min(hips.y,feet[k].y+std::sqrt(std::max(.472f,.855f*.855f-d.x*d.x-d.z*d.z)));
  }
  if(t>0)hips=fall.pelvis(hips);
  hipTwist+=.037f*settle;
  twist+=-.046f*settle+.011f*attention;
  hips.y-=.004f*settle*settle*(1-fall.weight);
  Basis waist=t>0?fall.trunk(hips,hipTwist,0,0,false):shift(hips)*yaw(hipTwist)*roll(cycle.rock*free);
  set(0,scaled(waist,width,1,width));
  float lean=.084f+.153f*run+.155f*drive-.121f*load-.227f*recoil+.077f*guard-.105f*brace;
  if(archery)lean=.056f-.075f*draw.open+.08f*run;
  if(polearm)lean+=.086f*drive;
  if(axe)lean+=.095f*drive;
  if(grip==Grip::Cart)lean=.17f+.06f*run;
  if(labour)lean=work.lean;
  if(civilian)lean=fight.lean+.141f*run-.193f*recoil;
  lean-=.012f*breath;
  float bank=(labour?work.bank:side*.104f*load-.086f*drive-.091f*recoil-.045f*stride)+.022f*settle;
  if(civilian)bank=fight.bank+.022f*settle-.084f*recoil-.045f*stride;
  if(grip==Grip::Relaxed||tool||(!labour&&grip!=Grip::Cart))
    lean=std::lerp(lean,cycle.lean,free);
  bank=std::lerp(bank,cycle.bank,shoulders);
  V torso=hips+V{0,.004f*breath*(1-fall.weight),0};
  Basis chest=t>0?fall.trunk(torso,twist,lean,bank,true):shift(torso)*yaw(twist)*pitch(lean)*roll(bank);
  set(1,scaled(chest,width,1,width));
  Basis head=shift(chest.at({0,.661f,.015f}))*yaw((archery?-.035f*draw.open:.182f*twist)+.008f*breath+attention)*
        pitch(-.58f*u.aimPitch+.041f+.014f*std::sin(.81f*seconds+style*12)+.048f*run+.114f*guard-.18f*recoil);
  set(helm,t>0?fall.head(chest,head):head);
  auto sheath=waist*shift({.192f*width,.084f,-.037f})*pitch(.987f+.063f*stride)*roll(.174f);
  if(t>0){
    float release=ease((fall.t-.15f)/.428f);
    auto flat=yaw(fall.turn-.33f)*pitch(fall.forward?1.55f:-1.55f);
    sheath.y=(sheath.y*(1-release)+flat.y*release).unit();
    sheath.z=sheath.x.cross(sheath.y).unit();sheath.x=sheath.y.cross(sheath.z);
    sheath.p.y=std::max(.047f,sheath.p.y);
    if(sheath.y.y>.002f)sheath.y.y=std::min(sheath.y.y,(sheath.p.y-.032f)/.91f);
  }
  set(22,sheath);
  {
    set(21,shift(chest.at({0,.474f,-.127f}))*yaw(twist*.51f)*
        pitch(.31f*run+.012f*breath+.089f*stride-.28f*fall.spine)*roll(.019f*settle-.098f*stride));
  }
  // Project both palms together onto the two reachable spheres so
  // independent arm clamps cannot pull the guide hand off the shaft.
  if(paired){
    const auto spear=people::thrustPose(phase,bounce,stride,guard,false);
    work.hands[0]=spear.front;work.hands[1]=spear.rear;
    work.tilt=spear.tilt;work.sweep=spear.sweep;
  }
  if(grip==Grip::Chop||grip==Grip::Mine||paired){
    for(int pass=0;pass<3;pass++)for(int k:{1,0}){
      V start=chest.at({(k?-.204f:.204f)*width,.443f,0});
      V reach=work.hands[k]-start;
      if(reach.dot(reach)>.665f*.665f){
        V adjust=reach.unit()*.665f-reach;
        work.hands[0]=work.hands[0]+adjust;
        work.hands[1]=work.hands[1]+adjust;
      }
    }
  }
  for(int k=0;k<2;k++){
    const float s=k?-1.f:1.f;
    V start=waist.at({s*.099f*width,0,0});
    V foot=t>0?fall.ankle(k,feet[k],start):feet[k];
    float fold=fall.forward?1.f:-1.f;
    float open=ease((fall.t-.166f)/.631f);
    float boot=toe[k]*(1-open)+fold*(fall.forward?2.72f:1.15f)*open;
    if(t>0)foot.y=std::max(foot.y,.092f*std::abs(std::cos(boot))+.192f*std::max(0.f,std::sin(boot)));
    V kneePole=yaw(fall.turn).dir({s*(.198f+1.13f*open),-fold*open,1-open});
    V knee=bend(start,foot,kneePole,.43f);
    if(t>0)knee=people::groundBend(start,foot,knee,.097f,s);
    set(3+k*3,limb(start,knee,.435f));
    set(4+k*3,limb(knee,foot,.415f));
    set(5+k*3,shift(foot)*yaw(turn[k]*(1-open)+(fall.turn+s*.62f)*open)*pitch(boot));
    V shoulder=chest.at({s*.204f*width,.443f,0});
    V hand;
    float sweep=0,tilt=0,edgeAngle=0;
    if(labour||paired){
      hand=work.hands[k];tilt=work.tilt;sweep=work.sweep;edgeAngle=work.edge;
    }else if(civilian){
      hand=fight.palm[k]+V{0,-.042f*recoil,-.066f*recoil};
      tilt=fight.tilt;sweep=fight.sweep;
    }else if(!k){
      hand={.278f+.072f*style+.121f*drive-.18f*guard-.061f*brace,
          1.164f+.151f*guard+.038f*stride+.058f*recoil+bounce+.085f*build,
          .429f+.155f*guard-.093f*drive-.13f*stride-.136f*brace+.078f*load};
    }else{
      auto swing=people::swingPose(u.strike,axe,phase,stride,run,breath,style,bounce,u.checked,u.highGuard);
      hand=swing.hand;tilt=swing.tilt;sweep=swing.sweep;edgeAngle=swing.edge;
      hand=hand+V{-.059f*guard,.164f*guard-.047f*recoil,-.077f*recoil+.079f*guard};
      tilt-=.574f*guard;sweep+=.398f*guard;
    }
    if(!k&&(grip==Grip::Sword||axe)){
      float clear=wave(phase,.031f,side>0?.32f:.685f,.983f);
      hand=hand+V{.102f,-.084f,-.174f}*clear;
    }
    if(archery){
      auto arms=people::drawPose(phase,bounce,stride,u.drawLimit);
      hand=k?arms.nock:arms.bow;
      // Aim both hands around the same shoulder line seen by another
      // player. Keep the nock, stave and string in one bow plane.
      const V pivot={0,1.48f+bounce,0};
      hand=pivot+pitch(-u.aimPitch*arms.open).dir(hand-pivot);
    }else if(tool){
      if(k){
        float angle=grip==Grip::Pick?.232f:grip==Grip::Mallet?1.161f:.611f;
        hand={grip==Grip::Pick?-.35f:-.311f,(grip==Grip::Mallet?.805f:.931f)+bounce,
              .199f+(grip==Grip::Pick?.069f:grip==Grip::Mallet?.163f:.114f)*stride+(grip==Grip::Pick?.07f:0.f)};
        tilt=angle+(grip==Grip::Pick?.084f:grip==Grip::Mallet?.203f:.148f)*stride;
        sweep=-.081f-.13f*u.burden;edgeAngle=-pi*.5f;
      }
    }else if(polearm&&!paired&&k){
      float level=ease(phase/.304f)-ease((phase-.744f)/.256f);
      float jab=ease((phase-.318f)/.262f)-ease((phase-.614f)/.288f);
      hand={-.317f+.159f*jab,1.15f+.066f*level+.09f*jab+bounce,.196f-.13f*level+.712f*jab};
      tilt=.249f+.241f*run+(1.308f-.241f*run)*level+.037f*jab;
      sweep=.102f;
    }else if(grip==Grip::Cart){
      hand={s*.315f,.88f,.35f};
    }
    if((grip==Grip::Sword||axe||polearm) && ((k&&u.emptyRight)||(!k&&u.emptyLeft)))
      hand={s*.299f,.804f+bounce,.123f-s*.2f*stride};
    if(grip==Grip::Relaxed || (tool&&!k)){
      float pump=ease((run-.4f)/.55f);
      hand={s*(.257f+.014f*build+u.hemClearance*(1-.35f*pump)),.724f+.211f*pump+bounce-.072f*s*stride,
            .092f+.087f*pump-s*(.313f+.122f*pump)*stride};
    }
    const bool swingFree=grip==Grip::Relaxed||(tool&&!k)||
      ((grip==Grip::Sword||axe||polearm)&&((k&&u.emptyRight)||(!k&&u.emptyLeft)));
    if(swingFree&&free>0){
      auto target=cycle.hand[k];
      target.x+=s*u.hemClearance*(1-.55f*u.travel.run);
      hand=hand+(target-hand)*free;
    }
    if(grip!=Grip::Cart&&!paired)hand=hand+V{.019f*settle,(s*.006f*settle+.003f*breath)*restWeight,
                s*.013f*settle+.005f*std::sin(clock-.65f)*restWeight};
    if(!paired)tilt+=.013f*settle;
    if(k&&!u.emptyRight&&t<=0&&(grip==Grip::Sword||axe)&&u.swingRoom<2.f){
      auto swing=people::closeCut({hand,tilt,sweep,edgeAngle},u.strike,axe,phase,u.swingRoom,u.checked);
      hand=swing.hand;tilt=swing.tilt;sweep=swing.sweep;
    }
    if(t>0)hand=fall.palm(k,hand,shoulder);
    V reach=hand-shoulder;
    if(reach.dot(reach)>.668f*.668f)hand=shoulder+reach.unit()*.668f;
    V pole=civilian?fight.pole[k]:V{s*.61f,-1,-.58f};
    if(swingFree&&free>0){
      V intended=cycle.elbow[k]-shoulder;
      intended.x+=s*(.016f+u.hemClearance*.65f);
      // An elbow target is a pole direction, not a bone length.
      pole=pole+(intended.unit()-pole)*free;
    }
    if(archery&&k)pole={-1.48f,-1.05f+1.19f*draw.open,-.58f-.8f*draw.open};
    if(archery&&!k)pole={.91f,-.62f,-.31f};
    if(t>0){
      float openArm=ease((fall.t-.096f)/.45f);
      pole=pole*(1-openArm)+yaw(fall.turn).dir({s*.51f,-.47f,-.97f})*openArm;
    }
    V elbow=bend(shoulder,hand,pole,.34f);
    if(t>0)elbow=people::groundBend(shoulder,hand,elbow,.087f,s);
    set(9+k*2,limb(shoulder,elbow,.34f));
    Basis forearm=limb(elbow,hand,.34f);
    // Roll the wrist towards the handle. Limit pronation near full
    // extension, where projection onto the wrist plane is ill-conditioned.
    if((k&&!u.emptyRight)||(!k&&!u.emptyLeft)){
      V shaft=k||paired?(yaw(sweep)*pitch(tilt)).y:V{0,1,0};
      float x=shaft.dot(forearm.x),z=shaft.dot(forearm.z);
      float safe=.306f+.071f*ease((.18f-z)/.27f);
      float rollAngle=std::atan2(x,std::max(safe,z));
      forearm=forearm*yaw(rollAngle*(.89f-.48f*open));
    }
    if(grip==Grip::Fists||(grip==Grip::Throw&&k))
      forearm=forearm*yaw(-fight.roll[k]);
    set(10+k*2,forearm);
    Basis item=k||paired?shift(hand)*yaw(sweep)*pitch(tilt)*yaw(edgeAngle):
      shift(hand)*yaw(.434f+.207f*style-.439f*guard+.444f*drive+.185f*stride)*
          pitch(.025f-.201f*guard+.112f*brace-.071f*stride)*roll(.015f*breath);
    if(grip==Grip::Fists||(grip==Grip::Throw&&k))
      item={forearm.x,forearm.z,forearm.y*-1.f,hand};
    set(k?blade:board,t>0?fall.gear(k,item,hand):item);
  }
  set(15, shift(chest.at({.12f, .25f, -.235f})) * roll(.015f * breath) * pitch(-.14f + .07f * stride) *
                yaw(.035f * breath + .24f));

  if (u.severed) {
    // Evaluate the exact launch pose even when a frame was skipped or the camera just arrived.
    auto launch = u;
    launch.severed = 0;
    launch.death = 0;
    iso_crowd_instance start{};
    animate(launch, start, 1.f, time - t, id, grip);
    int joint = u.severed;
    const bool leg = joint < 9;
    int attached = leg ? joint + 1 : (joint == 10 ? board : blade);
    const float direction = joint == 4 || joint == 10 ? 1.f : -1.f;
    const auto original = readPose(start.joints[joint]);
    V origin = original.at({0, leg ? -.19f : -.165f, 0});
    V velocity =
        yaw(heading).dir({direction * (1.5f + u.seed * 1.6f), leg ? 1.5f : 2.23f, -.68f - 1.21f * u.seed});
    float lift = leg ? .105f : .093f;
    float landTime =
        (velocity.y + std::sqrt(velocity.y * velocity.y + 19.62f * std::max(.001f, origin.y - floor - lift))) /
        9.81f;
    float after = std::max(0.f, t - landTime);
    float flightTime = std::min(landTime, t) + .074f * (1 - std::exp(-8 * after));
    V centre = origin + velocity * flightTime;
    float bed = heightAt(centre.x, centre.z) + lift;
    centre.y = after > 0 ? bed + .088f * std::abs(std::sin(19 * after)) * std::exp(-6 * after)
                         : std::max(bed, origin.y + velocity.y * t - 4.905f * t * t);
    centre.y -= .95f * ease((t - 20) / 2);
    // Resolve the landing axis once. Reprojecting a spinning shin every
    // frame reverses the hinge when it passes through vertical.
    auto spinAt=[&](float clock){
      return yaw(4.5f*direction*clock)*roll((6.f+u.seed*3.6f)*clock);
    };
    float brake=std::clamp((t-landTime+.155f)/.31f,0.f,1.f);
    float angularTime=std::min(t,landTime+.155f)-.155f*brake*brake;
    auto spin=spinAt(angularTime);
    V axis=spinAt(landTime).dir(original.y).unit();
    V flat=V{axis.x,0,axis.z}.unit();
    V hinge=axis.cross(flat).unit();
    float angle=std::asin(std::min(1.f,std::abs(axis.y)))*ease((t-landTime+.187f)/.306f);
    centre.y=std::max(centre.y,bed+.142f*std::abs(spin.dir(original.y).y)*wave(t,landTime-.1f,landTime,landTime+.14f)
                              -.95f*ease((t-20)/2));
    auto rotate = [&](V v) {
      return v * std::cos(angle) + hinge.cross(v) * std::sin(angle) +
             hinge * (hinge.dot(v) * (1 - std::cos(angle)));
    };
    Basis flight = {rotate(spin.x), rotate(spin.y), rotate(spin.z), centre};
    Basis move = flight * shift(origin * (-1));
    auto detached = move * original;
    writePose(out.joints[joint], detached);
    auto gear = move * readPose(start.joints[attached]);
    if(!leg)
      gear=people::dropGear(readPose(start.joints[attached]),velocity,joint==10,t,heading);
    writePose(out.joints[attached], gear);
    auto upper = readPose(out.joints[joint - 1]);
    upper.p = upper.at({0, leg ? -.433f : -.344f, 0});
    writePose(out.joints[16], scaled(upper, .093f, .055f, .092f));
    writePose(out.joints[17], scaled(detached, .091f, .16f, .084f));
  }
}

} // namespace battle
