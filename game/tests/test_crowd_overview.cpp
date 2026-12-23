// Test the actual RTS renderer's crowd submission. The default test needs
// assets, but no display. Add --render image.rgba for a 2560x1440 GPU check.
#include "play/architecture.hpp"
#include "play/daylight.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>

using namespace battle;
using namespace battle::rts;
namespace {
void check(bool ok, const char *message) {
  if (!ok)
    throw std::runtime_error(message);
}

Settings setup() {
  Settings s;
  s.limit = maxSelection;
  for (int i = 0; i < players; ++i) {
    s.slots[i].seat = Seat::Human;
    s.slots[i].team = i % 2;
  }
  return s;
}

void ranks(World &w) {
  for (int i = 0; i < players; ++i) {
    auto &side = w.sides[i];
    float sign = i % 2 ? 1.f : -1.f;
    float flank = i < 2 ? -12.f : 12.f;
    side.capital = {sign * 54.f, flank};
    side.base = w.spawn(Kind::Town, i, side.capital);
    for (int j = 0; j < maxSelection; ++j) {
      Point p{sign * (13.f + j / 20 * 1.08f), flank + (j % 20 - 9.5f) * 1.08f};
      auto &o = w.objects[w.spawn(j < 140 ? Kind::Guard : Kind::Bowman, i, p)];
      while (!people::canWearArmour(people::bodyFor(o.appearance)))
        o.appearance = hash(o.appearance + 0x9e3779b9u);
      for (auto &piece : o.outfit.worn)
        piece.fit = people::bodyFor(o.appearance);
    }
  }
}

std::vector<int> order(World &w) {
  std::vector<int> selected;
  for (int i = 0; i < players; ++i) {
    Command march{Verb::AttackMove};
    march.p = {i % 2 ? -16.f : 16.f, w.sides[i].capital.z};
    for (int id : w.actors)
      if (w.objects[id].owner == i)
        march.ids.push_back(id);
    check(march.ids.size() == maxSelection, "control group truncated");
    // Exercise every formation at the selection cap, then march in line.
    for (auto form : {Formation::Column, Formation::Loose, Formation::Square, Formation::Line}) {
      check(w.apply(i, {Verb::Formation, int(form)}).empty() && w.apply(i, march).empty(),
            "field order rejected");
      for (int id : march.ids)
        check(w.objects[id].order.task == Task::AttackMove, "ignored formation member");
    }
    if (i == 0)
      selected = march.ids;
  }
  return selected;
}

void fogEffects(Actors &scene, const Screen &screen) {
  World w(setup(), [](World &) {});
  w.tick = 100;
  Point start{-4, 0}, end{0, 0}, hidden{4, 0};
  auto &sight = w.sight[0];
  sight.tiles.fill(1);
  sight.tiles[Vision::cell(start)] = sight.tiles[Vision::cell(end)] = 2;
  int wall = w.spawn(Kind::Wall, 1, hidden);
  auto count = [&](int seat = 0) { return scene.draw(w, seat, 1, screen).piece_count; };
  w.missiles = {{1, 0, 0, 95, 105, 1, start, end},
                {1, 0, 0, 95, 105, 1, hidden, end},
                {1, 0, 0, 95, 105, 1, start, hidden, false, false, false, 1.f},
                {0, 0, 0, 95, 105, 1, start, hidden},
                {0, 0, 0, 95, 105, 1, start, hidden, false, false, false, 1.f}};
  check(count() == 2, "hidden flight path disclosed or own aimed shot lost");
  w.shafts = {{99, 0, end}, {99, wall, end}, {99, 0, hidden}};
  check(count() == 3, "arrow on a hidden wall disclosed");
  w.effects = {{Effect::Fatal, start, {}, 60, 1}, {Effect::Fatal, hidden, {}, 60, 1}};
  check(count() == 4, "hidden casualty disclosed");
  check(count(-1) == 10, "observer lost combat effects");
  w.config.fog = false;
  check(count() == 10, "combat effects missing without fog");
}

void compare(Actors &scene, World &w, const Screen &screen, const std::vector<int> &selection) {
  scene.reset();
  auto full = scene.draw(w, 0, .5f, screen, selection);
  check(full.count == w.actors.size(), "troops disappeared from the overview");
  check(std::ranges::count(std::span(full.instances, full.count), 1.f, &iso_crowd_instance::selection) ==
            maxSelection,
        "selection markers missing");
  std::vector poses(full.instances, full.instances + full.count);
  std::vector pieces(full.pieces, full.pieces + full.piece_count);
  // A single-figure submission is the serial reference. Check the full
  // transforms, including equipment, in the original simulation order.
  auto all = std::move(w.actors);
  size_t part = 0;
  scene.reset();
  for (size_t i = 0; i < all.size(); ++i) {
    w.actors.assign(1, all[i]);
    auto one = scene.draw(w, 0, .5f, screen, selection);
    check(one.count == 1 && !std::memcmp(one.instances, &poses[i], sizeof(poses[i])), "pose divergence");
    check(part + one.piece_count <= pieces.size(), "extra equipment");
    if (one.piece_count)
      check(!std::memcmp(one.pieces, pieces.data() + part, one.piece_count * sizeof(*one.pieces)),
            "equipment divergence");
    part += one.piece_count;
  }
  check(part == pieces.size(), "equipment lost in crowd");
  w.actors = std::move(all);
  std::printf("Overview  %zu matching poses  %zu matching parts  %zu selected\n", poses.size(), part,
              selection.size());
}

void benchmark(Actors &scene, World &w, const Screen &screen, const std::vector<int> &selection,
               unsigned expected) {
  using Clock = std::chrono::steady_clock;
  std::array<double, 60> elapsed{};
  double total = 0;
  for (int n = -6; n < int(elapsed.size()); ++n) {
    if (n % 3 == 0)
      w.step();
    auto start = Clock::now();
    auto crowd = scene.draw(w, 0, (n + 6) % 3 / 3.f, screen, selection);
    auto end = Clock::now();
    check(crowd.count == expected, "unexpected number of visible fighters");
    if (n >= 0)
      total += elapsed[n] = std::chrono::duration<double, std::milli>(end - start).count();
  }
  std::ranges::sort(elapsed);
  std::printf("CPU crowd submission  %u troops  %.3f ms mean  %.3f ms p95\n", expected,
              total / elapsed.size(), elapsed[elapsed.size() * 95 / 100]);
}

void render(Actors &scene, World &w, Screen screen, const char *path) {
  auto require = [](iso_result result) { check(result == ISO_OK, iso_last_error()); };
  iso_engine_desc desc = ISO_INIT(iso_engine_desc);
  desc.width = screen.w;
  desc.height = screen.h;
  iso_engine *handle = nullptr;
  require(iso_engine_create(&desc, &handle));
  std::unique_ptr<iso_engine, decltype(&iso_engine_destroy)> engine(handle, iso_engine_destroy);
  iso_engine_info info = ISO_INIT(iso_engine_info);
  require(iso_engine_get_info(handle, &info));
  iso_frame frame = ISO_INIT(iso_frame);
  frame.camera = screen.cam;
  frame.sun_elevation = .66f;
  frame.sun_azimuth = -2.19f;
  Landscape landscape(handle, frame, [](float) {});
  landscape.flush();
  Daylight daylight;
  scene.samples = info.hardware_rays ? 2 : 0;
  iso_crowd crowd{};
  iso_stats stats = ISO_INIT(iso_stats);
  constexpr int warmup = 21, frames = 60;
  std::array<float, frames> gpu{};
  // Rotate from the side-on deployment to the diagonal command view.
  // Give the terrain history time to settle after the camera turns.
  for (int i = 0; i < 2 * (warmup + frames); ++i) {
    if (i == warmup + frames) {
      screen.cam.heading = 1;
      screen.cam.view_height = 33;
      frame.camera = screen.cam;
    }
    if (i % 3 == 0)
      w.step();
    float alpha = i % 3 / 3.f;
    frame.time = (w.tick + alpha) * tickSeconds;
    scene.draw(w, 0, alpha, screen);
    Architecture::draw(scene, w, 0, screen, alpha);
    crowd = scene.finish();
    frame.crowd = &crowd;
    daylight.apply(frame, Architecture::assets(scene), w.tick);
    require(iso_render(handle, &frame, nullptr));
    require(iso_get_stats(handle, &stats));
    int sample = i - (2 * warmup + frames);
    if (sample >= 0)
      gpu[sample] = stats.gpu_milliseconds;
  }
  std::vector<uint8_t> pixels(size_t(screen.w) * screen.h * 4);
  require(iso_read_pixels(handle, pixels.data(), pixels.size()));
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char *>(pixels.data()), std::streamsize(pixels.size()));
  check(bool(out), "capture failed");
  std::printf("%s  %dx%d  height %.1f  heading %u  %u samples  %u figures  %u parts\n", info.device,
              screen.w, screen.h, screen.cam.view_height, screen.cam.heading, scene.samples, crowd.count,
              crowd.piece_count);
  std::ranges::sort(gpu);
  std::printf("GPU  %d frames  %.3f ms median  %.3f ms p95\n", frames, gpu[frames / 2],
              gpu[frames * 95 / 100]);
}

} // namespace
int main(int argc, char **argv) try {
  check(argc == 2 || (argc == 4 && std::string_view(argv[2]) == "--render"),
        "test_crowd_overview <art directory> [--render image.rgba]");
  Actors scene(argv[1], true, true);
  Screen screen{2560, 1440, {{0, 1.4, 0}, 0, 34}};
  fogEffects(scene, screen);
  World w(setup(), ranks);
  auto selection = order(w);
  const unsigned troops = unsigned(w.actors.size());
  auto &inside = w.objects[selection[0]];
  inside.inside = w.sides[0].base;
  check(scene.draw(w, 0, 1, screen).count == troops / 2 - 1, "fog or garrison exposed");
  inside.inside = 0;
  benchmark(scene, w, screen, selection, troops / 2);
  w.config.fog = false;
  for (auto &sight : w.sight)
    sight.tiles.fill(2);
  compare(scene, w, screen, selection);
  benchmark(scene, w, screen, selection, troops);
  auto close = screen;
  close.cam.view_height = 5;
  close.cam.target[0] = w.objects[selection[0]].p.x;
  close.cam.target[2] = w.objects[selection[0]].p.z;
  auto count = scene.draw(w, 0, 1, close).count;
  check(count > 0 && count < troops / 2, "close camera did not isolate fighters");
  bool arrows = false;
  while (w.tick < 100 && !w.finished()) {
    w.step();
    arrows |= !w.missiles.empty();
  }
  auto clash = scene.draw(w, 0, 1, screen);
  check(clash.count == troops && arrows, "fighters or archery missing at contact");
  if (argc == 4)
    render(scene, w, screen, argv[3]);
} catch (const std::exception &e) {
  std::fprintf(stderr, "%s\n", e.what());
  return 1;
}
