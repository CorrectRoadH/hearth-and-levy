#include "field.hpp"
#include "inspection/catalogue.hpp"
#include <cstdio>
#include <cstdlib>
using namespace battle;
using namespace battle::rts;
using namespace battle::rts::catalogue;
namespace {
float norm(V a) { return std::sqrt(a.dot(a)); }
void check(bool pass, const Clip &c, int frame, const char *why) {
  if (!pass) {
    std::fprintf(stderr, "%s frame %d: %s\n", c.name, frame, why);
    std::exit(1);
  }
}
} // namespace
int main() {
  std::puts("clip,samples,peak_jump_mm,joint,frame,peak_turn_deg,axis_joint,axis_frame,peak_length_error_mm");
  for (auto &c : clips) {
    float jump = 0, angle = 0, stretch = 0;
    int who = 0, when = 0, spin = 0, spinAt = 0;
    auto loadout = kit(c);
    int n = std::max(c.frames, 60);
    for (int body = 0; body < 2; body++) {
      Motion m;
      m.stature = body ? .947f : 1.f;
      m.seed = .51f;
      m.emptyRight = loadout.gear.weapon == Weapon::None;
      m.emptyLeft = loadout.gear.shield == Shield::None && loadout.gear.weapon != Weapon::Bow;
      iso_crowd_instance prev{};
      V initial[2]{};
      for (int frame = -60; frame < n; frame++) {
        prepare(m, c, frame, body);
        if (frame < 0)
          continue;
        iso_crowd_instance rig{};
        animate(m, rig, 1, step * frame, 3, loadout.grip());
        for (int j = 0; j < 15; j++) {
          auto now = readPose(rig.joints[j]);
          for (float v : rig.joints[j])
            check(std::isfinite(v), c, frame, "non-finite transform");
          check(now.x.cross(now.y).dot(now.z) > .12f, c, frame, "collapsed or mirrored joint");
          if (j == 5 || j == 8) {
            if (!frame)
              initial[j == 8] = now.p;
            if (c.study == Study::Idle || c.study == Study::Work ||
                (loadout.grip() == Grip::Bow && c.study == Study::Attack))
              check(norm(now.p - initial[j == 8]) < .0002f, c, frame, "boot slide at rest or at work");
          }
          if (j == 3 || j == 4 || j == 6 || j == 7 || (j >= 9 && j <= 12)) {
            float length = j < 9 ? (j == 3 || j == 6 ? .435f : .415f) : .34f;
            stretch = std::max(stretch, std::abs(norm(now.y) / m.scale() - 1) * length);
          }
          if (!frame)
            continue;
          auto last = readPose(prev.joints[j]);
          float travel = norm(now.p - last.p);
          if (travel > jump) {
            who = j;
            when = frame;
            jump = travel;
          }
          float turn =
              std::acos(std::clamp((now.x.unit().dot(last.x.unit()) + now.y.unit().dot(last.y.unit()) +
                                    now.z.unit().dot(last.z.unit()) - 1) *
                                       .5f,
                                   -1.f, 1.f)) *
              180 / pi;
          if (turn > angle) {
            angle = turn;
            spin = j;
            spinAt = frame;
          }
          if (c.study == Study::Fall && frame >= n - 5)
            check(travel < .002f, c, frame, "body still moving after settlement");
        }
        if (c.study == Study::Fall && frame == n - 1) {
          for (int j : {0, 2, 5, 8, 13, 14}) {
            auto p = readPose(rig.joints[j]).p;
            float h = p.y - heightAt(p.x, p.z);
            check(h > -.04f && h < .34f, c, frame, "ground contact");
          }
        }
        prev = rig;
      }
    }
    check(angle < 49.f, c, spinAt, "joint flipped");
    check(jump < (c.study == Study::Fall ? .205f : .112f), c, when, "joint jumped");
    check(stretch < .023f, c, when, "stretched arm or leg");
    std::printf("%s,%d,%.2f,%d,%d,%.1f,%d,%d,%.2f\n", c.name, n, 1000 * jump, who, when, angle, spin, spinAt,
                1000 * stretch);
  }
}
