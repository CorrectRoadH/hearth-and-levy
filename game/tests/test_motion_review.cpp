#include "people/character.hpp"
#include "people/combat_pose.hpp"
#include "people/improvised.hpp"
#include <cstdio>
#include <cstdlib>
using namespace battle;
using namespace battle::people;
namespace {
void require(bool ok, const char *message) {
  if (ok)
    return;
  std::fprintf(stderr, "%s\n", message);
  std::exit(1);
}
float length(V v) { return std::sqrt(v.dot(v)); }
void civilianReview() {
  require(Equipment{}.grip(Action::Fight)==Grip::Fists &&
          Equipment{Weapon::Stick}.grip(Action::Fight)==Grip::Stick &&
          Equipment{Weapon::Stone}.grip(Action::Fight)==Grip::Throw, "civilian weapon grip");
  float peakHand=0,peakElbow=0,peakClub=0;
  bool bodies[2]{};
  for(int id=0;id<64;++id){
    Motion m;
    Person::generate(id).fit(m);
    bodies[m.female]=true;
    m.planted=m.sampledPhase=true;
    stepFeet(m,true);
    for(auto grip:{Grip::Fists,Grip::Stick,Grip::Throw})
      for(auto strike:{Strike::right,Strike::left,Strike::overhead}){
        if(grip==Grip::Throw&&strike!=Strike::overhead)continue;
        m.strike=strike;
        m.emptyLeft=grip!=Grip::Fists;
        V feet[2]{},hands[2]{},elbows[2]{},tip{},lastPalm[2]{};
        // Include the exact hit instant between the sixty display samples.
        for(int frame=0;frame<=60;++frame){
          m.phase=frame==35?contact:frame*step;
          m.loosedStone=grip==Grip::Throw&&m.phase>=contact;
          m.emptyRight=m.loosedStone;
          iso_crowd_instance native{},eye{};
          animate(m,native,1,frame*step,id,grip);
          auto sockets=animateArms(m,eye,{},frame*step,grip,{});
          auto at=[&](int i){return readPose(native.joints[i]);};
          for(int k:{0,1}){
            V hand=at(13+k).p,elbow=at(10+2*k).p,foot=at(5+3*k).p;
            require(length(hand-at(10+2*k).at({0,-.34f,0}))<.0001f,"detached civilian grip");
            const auto& palm=sockets.hand[k];
            if(sockets.closed[k]){
              auto fore=readPose(eye.joints[10+2*k]);
              require(length(fore.at({0,-forearmLength,0})-palm.at(gripWrist(k)))<.0001f,
                      "civilian wrist detached in first person");
              require(-fore.y.unit().dot(palm.z.unit())>.35f,"palm turned through wrist");
            }
            if(!frame){
              feet[k]=foot;
              if(grip==Grip::Fists)
                require(palm.p.z>.29f*m.scale()&&std::abs(palm.p.y)<.5f*palm.p.z&&
                        std::abs(palm.p.x)<.76f*palm.p.z,"guard outside camera");
            }else{
              peakHand=std::max({peakHand,length(hand-hands[k]),length(palm.p-lastPalm[k])});
              peakElbow=std::max(peakElbow,length(elbow-elbows[k]));
            }
            require(length(foot-feet[k])<.0001f,"civilian foot slid");
            hands[k]=hand;elbows[k]=elbow;lastPalm[k]=palm.p;
          }
          V end=at(14).at({0,.68f,0});
          if(grip==Grip::Stick&&frame)peakClub=std::max(peakClub,length(end-tip));
          tip=end;
          if(grip==Grip::Throw)
            require(stoneInHand(m)==(m.phase<contact),"rock visible after launch");
          if(m.phase!=contact)continue;
          if(grip==Grip::Fists){
            int active=strike==Strike::left?0:1;
            require(hands[active].z>.85f*m.scale()&&hands[1-active].z<.51f*m.scale(),
                    "punch missed or second hand dropped guard");
          }else if(grip==Grip::Stick){
            require(end.z>1.21f*m.scale()&&end.z<1.41f*m.scale(),"club missed contact");
          }else{
            const V release=V{0,native.foot[1],0}+V{-.10f,1.68f,.42f}*m.scale();
            require(length(hands[1]-release)<.026f,"stone left the wrong hand");
          }
        }
      }
  }
  require(bodies[0]&&bodies[1],"missing body type");
  require(peakHand<.136f&&peakElbow<.165f&&peakClub<.268f,"civilian joint discontinuity");
  std::printf("Civilian 60 Hz maxima across both bodies, hand %.4f m, elbow %.4f m, stick tip %.4f m\n",
              peakHand,peakElbow,peakClub);
}
} // namespace
int main() {
  civilianReview();
  float peakElbow = 0, peakWrist = 0, peakTip = 0;
  for (int id = 0; id < 64; id++) {
    Motion m;
    Person::generate(id).fit(m);
    m.planted = true;
    stepFeet(m, true);
    for (Grip grip :
         {Grip::Bow, Grip::Sword, Grip::BattleAxe, Grip::Spear, Grip::Chop, Grip::Mine, Grip::Hammer}) {
      int count = grip == Grip::Bow                          ? 93
                  : grip == Grip::Spear                      ? 63
                  : grip == Grip::Mine || grip == Grip::Chop ? 70
                                                             : 51;
      for (auto strike : {Strike::right, Strike::left, Strike::thrust, Strike::overhead}) {
        m.strike = strike;
        V feet[2]{}, elbows[2]{}, wrists[2]{}, lastTip{};
        for (int frame = 0; frame <= count; frame++) {
          m.phase = float(frame) / count;
          iso_crowd_instance rig{};
          animate(m, rig, 1, frame * step, id, grip);
          auto at = [&](int i) { return readPose(rig.joints[i]); };
          for (int k : {0, 1}) {
            V foot = at(5 + k * 3).p, elbow = at(10 + 2 * k).p, hand = at(13 + k).p;
            if (!frame)
              feet[k] = foot;
            require(length(feet[k] - foot) < .0001f, "planted boot moved");
            require(length(hand - at(10 + k * 2).at({0, -.34f, 0})) < .0001f, "grip detached from wrist");
            if (grip == Grip::Bow && frame) {
              peakElbow = std::max(peakElbow, length(elbows[k] - elbow));
              peakWrist = std::max(peakWrist, length(wrists[k] - hand));
            }
            elbows[k] = elbow;
            wrists[k] = hand;
          }
          if (grip == Grip::Bow && m.phase >= .475f && m.phase < contact) {
            require(length(wrists[0] - wrists[1]) > .60f * m.scale(), "lost full draw before release");
            require(std::abs(wrists[0].y - wrists[1].y) < .055f, "bow dropped before release");
          }
          if (grip == Grip::Sword) {
            V tip = at(14).at({0, .94f, 0});
            if (frame)
              peakTip = std::max(peakTip, length(tip - lastTip));
            lastTip = tip;
          }
          if ((grip == Grip::Mine || grip == Grip::Chop) && m.phase > .2f && m.phase < .76f) {
            V span = wrists[1] - wrists[0];
            require(length(span.cross(at(14).y.unit())) < .004f, "support hand left tool shaft");
          }
        }
      }
    }
  }
  std::printf("60 Hz maxima, 64 identities: bow elbow %.4f m, wrist %.4f m, sword tip %.4f m\n", peakElbow,
              peakWrist, peakTip);
  require(peakElbow < .12f && peakWrist < .063f, "archery joint discontinuity");
  require(peakTip < .39f, "blade discontinuity");
  require(Equipment{Weapon::Axe, Shield::Heater}.grip(Action::Fell) == Grip::BattleAxe,
          "shield used as a guide hand");
  require(Equipment{Weapon::Axe}.grip(Action::Fight) == Grip::BattleAxe, "worker used tree swing in combat");
}
