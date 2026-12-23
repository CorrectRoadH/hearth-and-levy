#include "field_views.hpp"
#include "terrain.hpp"
#include <cstdio>
#include <fstream>
#include <stdexcept>

namespace frontier_test {
using namespace battle;
using namespace battle::rts;
namespace {
void require(iso_result result) {
  if (result != ISO_OK)
    throw std::runtime_error(iso_last_error());
}
// Centre detail shots on a visible knot of engaged combatants. Both
// teams use the live stance, equipment and pose history at that tick.
Point contact(const World &w) {
  std::vector<Point> points;
  for (int id : w.actors) {
    auto &u = w.objects[id];
    if (u.active() && u.enemy && military(u.kind) && w.visible(0, u))
      points.push_back(u.p);
  }
  int most = 0;
  Point centre{};
  for (auto p : points) {
    int score = 0;
    Point sum{};
    for (auto q : points)
      if ((q - p).sq() < 11.f) {
        ++score;
        sum = sum + q;
      }
    if (score > most) {
      most = score;
      centre = sum * (1.f / score);
    }
  }
  return centre;
}
} // namespace
FieldViews::FieldViews(const std::filesystem::path &art, const std::filesystem::path &dest) : output(dest) {
  std::filesystem::create_directories(output);
  iso_engine_desc desc = ISO_INIT(iso_engine_desc);
  desc.width = screen.w;
  desc.height = screen.h;
  iso_engine *engine = nullptr;
  require(iso_engine_create(&desc, &engine));
  gpu.reset(engine);
  iso_engine_info info = ISO_INIT(iso_engine_info);
  require(iso_engine_get_info(engine, &info));
  frame.camera = screen.cam;
  scene = std::make_unique<Actors>(art, info.hardware_rays, true);
  scene->samples = info.hardware_rays ? 4 : 0;
  land = std::make_unique<Landscape>(engine, frame, [](float) {});
  woods = std::make_unique<Woodland>(*land);
  std::printf("Field camera %s %dx%d, %u samples\n", info.device, screen.w, screen.h, scene->samples);
}

void FieldViews::shot(const World &w, const char *label, Point p, float height, int heading) {
  auto &cam = screen.cam;
  cam.target[0] = p.x;
  cam.target[1] = heightAt(p.x, p.z) + 1.24f;
  cam.target[2] = p.z;
  cam.view_height = height;
  cam.heading = heading;
  woods->update(w, 1, 0);
  frame.camera = cam;
  frame.time = (w.tick + 1) * tickSeconds;
  scene->draw(w, 0, 1, screen);
  Architecture::draw(*scene, w, 0, screen, 1);
  iso_crowd crowd = scene->finish();
  frame.crowd = &crowd;
  scene->perspective(screen, frame);
  daylight.apply(frame, Architecture::assets(*scene), w.tick);
  for (int i = 0; i < 18; ++i)
    require(iso_render(gpu.get(), &frame, nullptr));
  std::vector<uint8_t> image(size_t(screen.w) * screen.h * 4);
  require(iso_read_pixels(gpu.get(), image.data(), image.size()));
  std::ofstream out(output / (std::string(label) + ".rgba"), std::ios::binary);
  out.write(reinterpret_cast<const char *>(image.data()), std::streamsize(image.size()));
  if (!out)
    throw std::runtime_error("Could not save field capture");
  std::printf("%s tick %d at %.1f %.1f, height %.1f heading %d, %u visible figures, %u pieces\n", label,
              w.tick, p.x, p.z, height, heading, crowd.count, crowd.piece_count);
}
void FieldViews::sample(const World &w, int n) {
  switch (n) {
  case 0:
    shot(w, "lines", {}, 33, 0);
    break;
  case 3 * tickRate:
    shot(w, "advance", {}, 32, 1);
    break;
  case 6 * tickRate:
    shot(w, "crossing", {}, 24, 1);
    break;
  case 9 * tickRate:
    shot(w, "battle", {}, 29, 0);
    shot(w, "contact", contact(w), 11, 1);
    break;
  case 12 * tickRate:
    shot(w, "melee", contact(w), 7.8f, 7);
    break;
  case 16 * tickRate:
    shot(w, "guard", contact(w), 6.f, 3);
    break;
  case 21 * tickRate:
    shot(w, "withdrawal", contact(w), 15, 0);
    break;
  }
}
} // namespace frontier_test
