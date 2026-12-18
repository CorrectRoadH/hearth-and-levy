#include "people/character.hpp"
#include "people/combat_pose.hpp"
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
} // namespace
int main() {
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
