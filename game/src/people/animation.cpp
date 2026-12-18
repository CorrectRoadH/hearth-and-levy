#include "animation.hpp"
#include "work.hpp"
#include "body.hpp"
#include "field.hpp"
namespace battle {
namespace {
// Solve elbows and knees in a bend plane. The hand/foot path is continuous at full reach.
V bend(V from, V end, V pole, float length) {
  V delta = end - from, dir = delta.unit();
  return from + delta * .5f +
         (pole - dir * dir.dot(pole)).unit() *
             std::sqrt(std::max(.00002f, length * length - delta.dot(delta) * .25f));
}
Basis limb(V a, V b, float length) {
  V y = (a - b).unit(), ref = std::abs(y.x) > .97f ? V{0, 0, 1} : V{1, 0, 0};
  V z = ref.cross(y).unit();
  return {y.cross(z), (a - b) * (1 / length), z, a};
}

} // namespace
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
  const float fall=ease((t-.042f)/(.615f+.157f*style));
  const float buckle=wave(t,0,.272f,.654f);
  const float size=u.scale();
  const float width=.915f+.167f*build;
  Basis root=yaw(heading+fall*(style-.5f)*1.83f)*pitch(-fall*1.57f)*roll(fall*(build-.5f)*1.67f);
  root=scaled(root,size,size,size);
  root.p={p.x,floor+(.154f*fall+.043f*wave(t,.61f,.75f,.882f))*size-.95f*ease((t-20)/2),p.z};
  auto set=[&](int joint,Basis local){writePose(out.joints[joint],root*local);};
  const bool labour=grip>=Grip::Relaxed;
  const float phase=labour?u.phase:std::max(0.f,u.phase-rewind/u.duration());
  const float run=u.running*(1-fall);
  // Respiration, load transfer and attention have different rhythms. Only
  // the ribs rise on inhalation. Weight settles over a planted foot.
  float seconds=time-t, clock=seconds*(1.31f+.33f*build)+u.seed*26;
  float breath=std::sin(clock-.16f*std::cos(clock));
  float restWeight=(1-run)*(1-fall)*(1-ease(phase/.18f)+ease((phase-.79f)/.21f));
  float balance=std::sin(seconds*(.59f+.14f*style)+u.seed*13);
  float settle=restWeight*(.63f*balance+.37f*std::sin(.39f*seconds+style*31));
  float glance=std::fmod(seconds+u.seed*15.f,15.f);
  float attention=restWeight*(.25f*(ease((glance-2.f)/.61f)-ease((glance-3.9f)/.89f))
                   -.19f*(ease((glance-9.f)/.72f)-ease((glance-10.f)/.71f)));
  const bool stab=u.strike==Strike::thrust,high=u.strike==Strike::overhead;
  const float side=u.strike==Strike::left ? 1.f : -1.f;
  const float load=wave(phase,0,.285f,.54f)*(1-fall);
  const float drive=wave(phase,.29f,.606f,.98f)*(1-fall);
  const float rebound=u.checked?wave(phase,contact,.721f,1)*(1-fall):0;
  const float recoil=wave(u.flinch+rewind,step,.188f,.29f)*(1-fall);
  const float brace=wave(u.block+rewind,step,.145f,.22f)*(1-fall);
  const float guard=wave(u.parry+rewind,step,.25f,.42f)*(1-fall);
  // The moving boot swings from heel lift to toe clearance to heel strike.
  // Transform the planted world point back to each interpolated body frame.
  V feet[2];
  float turn[2],toe[2];
  const Basis inverse=yaw(-heading);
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
  }
  float stride=std::clamp((feet[0].z-feet[1].z)*1.31f,-1.f,1.f)*run;
  float spring=std::max(feet[0].y,feet[1].y)-.099f;
  const float bounce=(-.033f*run+.184f*spring)*(1-fall);
  // Hips rotate before the shoulder, then the wrist and blade sweep across.
  float hipTwist=-.148f*(1-run)+side*(.195f*load-.235f*wave(phase,.23f,.526f,.846f))-.158f*stride;
  float twist=-.238f*(1-run)+.198f*stride+.011f*breath-.24f*guard+.235f*brace;
  twist+=side*(stab||high?.21f:.44f)*load+(side>0?-.193f:.669f)*drive-.26f*rebound;
  twist+=(side>0?-.31f:.40f)*wave(phase,.536f,.721f,.992f)*(u.checked?.13f:1.f);
  const float draw=wave(phase,.025f,.49f,.82f);
  if(grip==Grip::Bow)twist=-.83f*draw-.1f;
  if(grip==Grip::Tool)twist=-.24f*load+.32f*drive+.17f*stride;
  if(grip==Grip::Cart)twist=.04f*stride;
  V hips={.024f*settle+.033f*drive-.036f*stride,.919f+bounce-.054f*load-.071f*drive-.047f*guard,
          .131f*drive-.045f*load-.061f*rebound-.073f*recoil-.052f*brace};
  people::WorkPose work;
  if(labour){
    work=people::workPose(grip,phase,bounce,stride,run,u.targetDistance);
    hipTwist=work.pelvis;twist=work.twist;
    hips={.028f*settle-.028f*stride,.919f+bounce-work.drop,work.shift};
  }
  hips.y-=.24f*buckle;
  hips.z-=.056f*buckle;
  // Limit extension at the planted leg without changing the stance point.
  for(int k=0;k<2;k++){
    V d=feet[k]-hips-V{k?-.099f:.099f,0,0};
    hips.y=std::min(hips.y,feet[k].y+std::sqrt(std::max(.472f,.855f*.855f-d.x*d.x-d.z*d.z)));
  }
  hips=hips*(1-fall)+V{0,.802f,.012f}*fall;
  hipTwist+=.037f*settle;
  twist+=-.046f*settle+.011f*attention;
  hips.y-=.004f*settle*settle;
  Basis waist=shift(hips)*yaw(hipTwist*(1-fall));
  set(0,scaled(waist,width,1,width));
  float lean=.084f+.153f*run+.155f*drive-.121f*load-.227f*recoil+.077f*guard-.105f*brace;
  if(grip==Grip::Tool)lean+=.39f*drive;
  if(grip==Grip::Cart)lean=.17f+.06f*run;
  if(labour)lean=work.lean;
  lean-=.012f*breath*(1-fall);
  Basis chest=shift(hips+V{0,.004f*breath*(1-fall),0})*yaw(twist*(1-fall))*pitch(lean*(1-fall)+.167f*buckle)*
       roll((labour?work.bank:side*.104f*load-.086f*drive-.091f*recoil-.045f*stride)*(1-fall)+.022f*settle);
  set(1,scaled(chest,width,1,width));
  set(helm,shift(chest.at({0,.661f,.015f}))*yaw(.182f*twist+.008f*breath+attention+.41f*fall)*
        pitch(.041f+.014f*std::sin(.81f*seconds+style*12)+.048f*run+.114f*guard-.18f*recoil-.101f*fall));
  set(22,waist*shift({.192f*width,.084f,-.037f})*pitch(.987f+.063f*stride)*roll(.174f));
  {
    set(21,shift(chest.at({0,.474f,-.127f}))*yaw(twist*.51f)*
        pitch(.31f*run+.012f*breath+.089f*stride-.28f*fall)*roll(.019f*settle-.098f*stride));
  }
  for(int k=0;k<2;k++){
    const float s=k?-1.f:1.f;
    V start=waist.at({s*.099f*width,0,0});
    V foot=feet[k]*(1-fall)+V{s*(.24f+.147f*style),.052f+s*.053f,.006f+s*.09f}*fall;
    V knee=bend(start,foot,{s*(.198f+fall),0,1},.43f);
    set(3+k*3,limb(start,knee,.435f));
    set(4+k*3,limb(knee,foot,.415f));
    set(5+k*3,shift(foot)*yaw(turn[k]*(1-fall)+s*fall*.77f)*pitch(toe[k]-.41f*fall));
    V shoulder=chest.at({s*.204f*width,.443f,0});
    V hand;
    float sweep=0,tilt=0,edgeAngle=0;
    if(labour){
      hand=work.hands[k];tilt=work.tilt;sweep=work.sweep;edgeAngle=work.edge;
    }else if(!k){
      hand={.278f+.072f*style+.121f*drive-.18f*guard-.061f*brace,
          1.164f+.151f*guard+.038f*stride+.058f*recoil+bounce+.085f*build,
          .429f+.155f*guard-.093f*drive-.13f*stride-.136f*brace+.078f*load};
    }else{
      // Four authored paths. Blend through contact without stopping the blade.
      // A block branches only once contact has been resolved by the simulation.
      float cock=ease(phase/.326f);
      float strike=ease((phase-.316f)/.32f);
      float through=ease((phase-contact)/.20f);
      float recover=ease((phase-.758f)/.242f);
      auto path=[&](float ready,float drawn,float impact,float end,float deflected){
        float action=ready+(drawn-ready)*cock+(impact-drawn)*strike;
        action+=((u.checked?deflected:end)-impact)*through;
        return action+(ready-action)*recover;
      };
      const float rest=.914f+.177f*style+.129f*stride+.012f*breath;
      float guardHeight=.971f+.074f*style+bounce;
      float poised=.282f+.17f*stride+.008f*breath;
      if(stab){
        hand={path(-.348f,-.353f,-.092f,-.162f,-.46f),
          path(guardHeight,1.14f,1.31f,1.14f,1.26f),path(poised,.018f,.832f,.588f,.224f)};
        tilt=path(rest,1.23f,1.597f,1.76f,.811f);
        sweep=path(.114f,.315f,.096f,.142f,-.347f);
        edgeAngle=.16f;
      }else if(high){
        hand={path(-.347f,-.268f,-.137f,-.173f,-.326f),
          path(guardHeight,1.899f,1.394f,.793f,1.553f),path(poised,-.012f,.693f,.542f,.432f)};
        tilt=path(rest,-1.087f,1.716f,2.56f,.401f);
        sweep=path(.091f,-.19f,.16f,.26f,-.37f);
        edgeAngle=-1.57f;
      }else{
        hand={path(-.361f,side>0?.121f:-.726f,side>0?-.19f:-.076f,side>0?-.73f:.173f,-.443f),
          path(guardHeight,1.481f+.106f*build,1.231f+.13f*style,.917f,1.432f),
          path(poised,side>0?.471f:-.067f,.674f,.391f,.272f)};
        tilt=path(rest,1.051f,1.563f+.139f*build,1.953f,.858f);
        sweep=path(.165f-.402f*run,side*(side>0?1.13f:1.916f),.132f-side*.129f,-side*1.266f,side*.872f);
        edgeAngle=side>0?pi:.036f;
      }
      // The long edge runs along +X in the original weapon meshes.
      // Roll from forward guard into the authored cutting plane and back.
      if(edgeAngle>pi*.5f)edgeAngle-=2*pi;
      edgeAngle=-pi*.5f+(edgeAngle+pi*.5f)*cock*(1-recover);
      sweep+=(.165f-.402f*run-(stab?.114f:high?.091f:.165f-.402f*run))*(1-cock+recover);
      hand.x+=((stab?.348f:high?.347f:.361f)-.361f)*(1-cock+recover);
      hand=hand+V{-.094f*guard,-.047f*recoil,-.077f*recoil-.077f*guard};
    }
    if(grip==Grip::Bow){
      const float hold=wave(phase,0,.31f,.91f);
      const float loose=wave(phase,contact,.653f,.9f);
      if(!k)hand={.28f-.18f*hold,1.05f+.445f*hold+bounce,.299f+.46f*hold};
      else hand={-.197f+.126f*draw-.103f*loose,1.04f+.49f*hold+bounce,.292f-.206f*draw-.148f*loose};
    }else if(grip==Grip::Tool){
      if(!k)hand={.29f,.894f+bounce+.227f*load,.211f-.141f*stride+.176f*drive};
      else {
        hand={-.273f, .979f+.613f*load-.159f*drive+bounce, .248f+.342f*drive+.133f*stride};
        tilt=.388f-1.19f*load+1.852f*drive;
        sweep=.034f;
        edgeAngle=-1.57f;
      }
    }else if(grip==Grip::Spear&&k){
      hand={-.319f+.094f*drive,1.145f+.075f*drive+bounce,.189f-.209f*load+.473f*drive};
      tilt=.211f+.245f*run+1.19f*wave(phase,.025f,.372f,.96f)+.305f*drive;
      sweep=.117f;
      edgeAngle=0;
    }else if(grip==Grip::Cart){
      hand={s*.433f,.912f+bounce*.33f,-.064f};
    }
    if(grip==Grip::Sword && ((k&&u.emptyRight)||(!k&&u.emptyLeft)))
      hand={s*.299f,.804f+bounce,.123f-s*.2f*stride};
    if(grip==Grip::Relaxed || (grip==Grip::Tool&&!k)){
      hand={s*(.268f+.018f*build),.791f+bounce,.117f-s*.22f*stride};
    }
    if(grip==Grip::Tool&&k){
      hand.x-=.043f;hand.z-=.037f;hand.y-=.05f;
      tilt+=.233f*restWeight;
    }
    hand=hand+V{.019f*settle,(s*.006f*settle+.003f*breath)*restWeight,
                s*.013f*settle+.005f*std::sin(clock-.65f)*restWeight};
    tilt+=.013f*settle;
    hand=hand*(1-fall)+V{s*(.604f+.145f*style),.582f+.385f*build,.022f}*fall;
    V reach=hand-shoulder;
    if(reach.dot(reach)>.668f*.668f)hand=shoulder+reach.unit()*.668f;
    V elbow=bend(shoulder,hand,{s*(.61f+fall),-1,-.58f+.39f*fall},.34f);
    set(9+k*2,limb(shoulder,elbow,.34f));
    Basis forearm=limb(elbow,hand,.34f);
    // Roll the wrist towards the handle. Limit pronation near full
    // extension, where projection onto the wrist plane is ill-conditioned.
    if((k&&!u.emptyRight)||(!k&&!u.emptyLeft)){
      V shaft=k?(yaw(sweep)*pitch(tilt)).y:V{0,1,0};
      float x=shaft.dot(forearm.x),z=shaft.dot(forearm.z);
      float rollAngle=std::atan2(x,std::max(.2f,z));
      forearm=forearm*yaw(rollAngle*.89f);
    }
    set(10+k*2,forearm);
    if(!k)
      set(board,shift(hand)*yaw((.434f+.207f*style-.439f*guard+.444f*drive+.185f*stride)*(1-fall))*
          pitch((.025f-.201f*guard+.112f*brace-.071f*stride)*(1-fall))*roll(.015f*breath+.342f*fall));
    else
      set(blade,shift(hand)*yaw(sweep*(1-fall)-1.57f*fall)*pitch(tilt*(1-fall)+1.916f*fall)*yaw(edgeAngle));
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
    float lift = leg ? .095f : .086f;
    float landTime =
        (velocity.y + std::sqrt(velocity.y * velocity.y + 19.62f * std::max(.001f, origin.y - floor - lift))) /
        9.81f;
    float after = std::max(0.f, t - landTime);
    float travel = std::min(landTime, t) + .074f * (1 - std::exp(-8 * after));
    V centre = origin + velocity * travel;
    float bed = heightAt(centre.x, centre.z) + lift;
    centre.y = after > 0 ? bed + .088f * std::abs(std::sin(19 * after)) * std::exp(-6 * after)
                         : std::max(bed, origin.y + velocity.y * t - 4.905f * t * t);
    centre.y -= .95f * ease((t - 20) / 2);
    auto spin = yaw(6 * direction * travel) * roll((8 + u.seed * 5) * travel);
    V axis = spin.dir(original.y).unit();
    V flat = V{axis.x, 0, axis.z}.unit();
    // Settle the long axis onto the ground after the first bounce.
    V hinge = axis.cross(flat).unit();
    float angle = std::asin(std::clamp(std::abs(axis.y), 0.f, 1.f)) * ease((t - landTime + .12f) / .18f);
    auto rotate = [&](V v) {
      return v * std::cos(angle) + hinge.cross(v) * std::sin(angle) +
             hinge * (hinge.dot(v) * (1 - std::cos(angle)));
    };
    Basis flight = {rotate(spin.x), rotate(spin.y), rotate(spin.z), centre};
    Basis move = flight * shift(origin * (-1));
    auto detached = move * original;
    writePose(out.joints[joint], detached);
    auto gear = move * readPose(start.joints[attached]);
    if (!leg) {
      float settled = ease((t - landTime + .1f) / .27f);
      float a = std::atan2(gear.y.x, gear.y.z);
      Basis rest = yaw(a) * pitch(joint == 10 ? -1.57f : 1.57f);
      if (joint == 12) rest = rest * roll(1.57f);
      gear.x = gear.x * (1 - settled) + rest.x * settled;
      gear.y = gear.y * (1 - settled) + rest.y * settled;
      gear.z = gear.z * (1 - settled) + rest.z * settled;
      gear.p.y = gear.p.y * (1 - settled) +
                 (heightAt(gear.p.x, gear.p.z) + (joint == 10 ? .06f : .04f) - .95f * ease((t - 20) / 2)) * settled;
    }
    writePose(out.joints[attached], gear);
    auto upper = readPose(out.joints[joint - 1]);
    upper.p = upper.at({0, leg ? -.433f : -.344f, 0});
    writePose(out.joints[16], scaled(upper, .093f, .055f, .092f));
    writePose(out.joints[17], scaled(detached, .091f, .16f, .084f));
  }
}

} // namespace battle
