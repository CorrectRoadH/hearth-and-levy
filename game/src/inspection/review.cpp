#include "base/check.hpp"
#include "catalogue.hpp"
#include <cstdio>
#include <fstream>

namespace battle::rts {
using namespace catalogue;
void review(iso_engine *engine, Actors &scene, iso_frame &frame, Screen &s,
            const std::filesystem::path &dir,bool fallsOnly) {
  using game::check;
  std::filesystem::create_directories(dir);
  std::ofstream manifest(dir / "clips.csv");
  manifest << "clip,width,height,frames,fps\n";
  std::vector<uint8_t> buffer(size_t(s.w) * s.h * 4);
  for (const Clip &c : clips) {
    Fitting f;
    auto look = kit(c);
    Motion pose[2];
    f.hud = false;
    f.zoom = c.study == Fall ? 5.6f : c.study == Study::Attack || c.study == Deflect ? 3.85f : 3.24f;
    f.camera(s);
    s.cam.target[1] = heightAt(0, 0) + (c.study == Fall ? .7 : 1.11);
    frame.camera = s.cam;
    // Keep natural contact timing. For a short strike sample the return
    // to guard as well so all 60 sheet cells come from distinct frames.
    const int length = std::max(60, c.frames);
    manifest << c.name << ',' << s.w << ',' << s.h << ',' << length << ",60" << std::endl;
    if(fallsOnly && c.study!=Fall)continue;
    std::ofstream stream(dir / (std::string(c.name) + ".rgba"), std::ios::binary);
    std::ofstream tracks(dir / (std::string(c.name) + ".csv"));
    tracks << "frame,body,joint,x,y,z\n";
    for (unsigned pass : {0u, 6u}) {
      frame.debug_view = pass;
      pose[0] = Motion{};
      pose[1] = Motion{};
      for (int i = -60; i < length; i++) {
        scene.begin();
        float t = std::max(0, i) * step;
        for (int j = 0; j < 2; j++) {
          auto &m = pose[j];
          f.models[j].fit(m);
          prepare(m, c, i, j);
          if (i < -18)
            continue;
          catalogue::submit(scene, c, f.models[j], look, m, t);
          if (i >= 0 && pass == 0) {
            iso_crowd_instance skeleton;
            auto observed = m;
            observed.emptyLeft = look.gear.shield == Shield::None && look.gear.weapon != Weapon::Bow;
            observed.emptyRight = look.gear.weapon == Weapon::None;
            animate(observed, skeleton, 1, t, 3, look.grip());
            for (int k : {0, 1, 2, 5, 8, 10, 12, 13, 14, 23}) {
              Basis b = readPose(skeleton.joints[k == 23 ? 14 : k]);
              V p = b.p;
              // Track the working end, including the hammer's reversed head.
              if (k == 23) {
                switch (look.gear.weapon) {
                case Weapon::Axe:
                  p = b.at({.188f, .618f, 0});
                  break;
                case Weapon::Hammer:
                  p = b.at({.126f, .41f, 0});
                  break;
                case Weapon::Pick:
                  p = b.at({.309f, .579f, 0});
                  break;
                case Weapon::Sword:
                  p = b.at({0, .94f, 0});
                  break;
                case Weapon::Spear:
                  p = b.at({0, 1.415f, 0});
                  break;
                case Weapon::Bow:
                  p = readPose(skeleton.joints[13]).p;
                  break;
                default:
                  break;
                }
              }
              tracks << i << ',' << j << ',' << k << ',' << p.x << ',' << p.y << ',' << p.z << '\n';
            }
          }
        }
        if (i < -18)
          continue;
        auto cast = scene.finish();
        frame.crowd = &cast;
        frame.time = t;
        check(iso_render(engine, &frame, nullptr));
        if (i < 0)
          continue;
        check(iso_read_pixels(engine, buffer.data(), buffer.size()));
        if (!i) {
          size_t lit = 0;
          for (size_t p = 0; p < buffer.size(); p += 4)
            lit += buffer[p] > 12;
          std::printf("%s pass %u, %zu lit, %u characters, view %.2f\n", c.name, pass, lit, cast.count,
                      frame.camera.view_height);
          if (!lit)
            throw std::runtime_error("Missing review pass");
        }
        stream.write(reinterpret_cast<char *>(buffer.data()), std::streamsize(buffer.size()));
        if (!stream)
          throw std::runtime_error("Cannot write review frames");
      }
    }
    std::printf("%s   %d frames at 60 fps\n", c.name, length);
    std::fflush(stdout);
  }
}
} // namespace battle::rts
