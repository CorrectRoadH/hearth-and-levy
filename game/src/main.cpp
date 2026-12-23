#include "army.hpp"
#include "base/check.hpp"
#include "hud.hpp"
#include "platform/system.hpp"
#include "rts/app.hpp"
#include "usage.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <string_view>
#include <thread>
#include <vector>

namespace battle {
using game::check;
using Clock = std::chrono::steady_clock;
double elapsed(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

void announce(Controls& ui, const std::string& what) {
  ui.message = what;
  ui.flash = 1.4f;
}
void frameArmies(Screen& screen, const Battle& sim) {
  const float w = sim.extentX + 4, h = sim.extentZ + 3;
  auto& c = screen.cam;
  c.target[0] = 0;
  c.target[2] = 0;
  float a = c.heading * pi / 4, r = std::abs(std::cos(a)), s = std::abs(std::sin(a));
  const float aspect = float(screen.w) / screen.h;
  const float maximum = 248.f / std::max(aspect * r + 1.732f * s, aspect * s + 1.732f * r);
  c.view_height = std::clamp(std::max((w * r + h * s) * 2.25f / aspect, (w * s + h * r) * 1.52f), 13.f, maximum);
}
void select(Battle& sim, const Screen& s, const Controls& ui, bool add) {
  const bool click = (ui.mouse - ui.down).sq() < 25;
  int nearest = -1;
  float best = std::max(12.f, .67f * s.h / s.cam.view_height);
  best *= best;
  for (int i = 0; i < sim.each; i++) {
    auto& u = sim.units[i];
    if (!u.alive()) continue;
    auto p = s.project(u.p, heightAt(u.p.x, u.p.z) + .95f);
    if (!add) u.selected = false;
    if (click) {
      float d = (p - ui.mouse).sq();
      if (d < best) {
        best = d;
        nearest = i;
      }
    } else if ((p.x - ui.down.x) * (p.x - ui.mouse.x) <= 0 && (p.z - ui.down.z) * (p.z - ui.mouse.z) <= 0)
      u.selected = true;
  }
  if (nearest >= 0) sim.units[nearest].selected = !sim.units[nearest].selected;
}

void input(iso_engine* engine, Window& window, Screen& s, Controls& ui, Battle& sim, float dt) {
  auto& c = s.cam;
  if (const auto area = window.size(); area.w >= 2 && area.h >= 2) {
    s.w = area.w;
    s.h = area.h;
    check(iso_engine_resize(engine, s.w, s.h));
  }
  const auto restart = [&](int each) {
    sim = Battle(each);
    if (each >= 8192) s.cam.heading = 0;
    frameArmies(s, sim);
    ui.attack = false;
    ui.dragging = false;
    ui.flash = 0;
    announce(ui, std::to_string(each * 2) + " soldiers");
  };
  for (auto [event, key, m] : events) {
    if (event == Signal::FocusLost) {
      ui.dragging = false;
      ui.keys.fill(false);
      continue;
    }
    if (event == Signal::KeyDown || event == Signal::KeyUp) ui.keys[size_t(key) % ui.keys.size()] = event == Signal::KeyDown;
    if (event == Signal::Wheel) c.view_height *= std::pow(.865f, float(key) / wheelNotch);
    if (event == Signal::Move) ui.mouse = m;
    if (event == Signal::LeftDown || event == Signal::RightDown) {
      if (ui.show && s.w >= 920 && s.h >= 480 && m.x >= 24 && m.x <= 172 && m.z >= s.h - 168 && m.z <= s.h - 20 &&
          event == Signal::LeftDown) {
        c.target[0] = (m.x - 98) / .81;
        c.target[2] = (m.z - s.h + 94) / .81;
        continue;
      }
      if (ui.attack || event == Signal::RightDown) {
        if (sim.selected()) {
          double target[3];
          check(iso_pick(engine, &c, m.x, m.z, target));
          ui.mark = {std::clamp(float(target[0]), -88.f, 88.f), std::clamp(float(target[2]), -88.f, 88.f)};
          sim.command(ui.attack ? Order::assault : Order::march, ui.mark);
          announce(ui, ui.attack ? "Attack move" : "Move into formation");
        } else
          announce(ui, "Select Azure soldiers first");
        ui.attack = false;
        ui.dragging = false;
      } else {
        ui.dragging = true;
        ui.down = ui.mouse = m;
      }
    }
    if (event == Signal::LeftUp && ui.dragging) {
      ui.mouse = m;
      select(sim, s, ui, (key & Held::Shift) != 0);
      ui.dragging = false;
    }
    if (event != Signal::KeyDown) continue;
    if (key == Key::Escape) {
      if (ui.attack)
        ui.attack = false;
      else if (sim.selected())
        sim.select(99);
      else
        open = false;
    }
    if (key == Key::Space) ui.paused = !ui.paused;
    if (key == Key::Tab) ui.show = !ui.show;
    if (key == Key::F11) window.fullscreen(!window.fullscreen());
    if (key == Key::Plus || key == Key::PadAdd) ui.speed = std::min(2.f, ui.speed * 2);
    if (key == Key::Minus || key == Key::PadSubtract) ui.speed = std::max(.125f, ui.speed * .5f);
    if (key == 'Q') c.heading = (c.heading + 7) % 8;
    if (key == 'E') c.heading = (c.heading + 1) % 8;
    if (key == 'R') restart(sim.each);
    if (key == Key::Home) frameArmies(s, sim);
    if (key >= Key::F1 && key <= Key::F6) restart(std::array{128, 512, 1024, 4096, 8192, 12288}[key - Key::F1]);
    if (key >= '1' && key <= '4') {
      sim.select(key == '4' ? -1 : int(key - '1'));
      ui.attack = false;
    }
    if (key == 'C' || key == 'H') {
      if (!sim.selected()) sim.select(-1);
      sim.command(key == 'C' ? Order::charge : Order::hold);
      ui.attack = false;
      announce(ui, key == 'C' ? "Charge" : "Hold position");
    }
    if (key == 'F' && sim.selected()) ui.attack = true;
  }
  events.clear();
  const float half = c.heading * pi / 4;
  const float x = std::abs(std::cos(half)), z = std::abs(std::sin(half)), aspect = float(s.w) / s.h;
  const float across = .5f * std::max(aspect * x + 1.732f * z, aspect * z + 1.732f * x);
  c.view_height = std::clamp(c.view_height, 3.1f, 124.f / across);
  if (window.focused()) {
    const auto& down = ui.keys;
    float right = float((down['D'] || down[Key::Right]) - (down[Key::Left] || down['A']));
    float up = float((down['W'] || down[Key::Up]) - (down['S'] || down[Key::Down])) * 1.73f;
    float a = c.heading * pi / 4, v = dt * c.view_height * (down[Key::Shift] ? 1.25f : .59f);
    c.target[0] += (right * std::cos(a) - up * std::sin(a)) * v;
    c.target[2] += (-right * std::sin(a) - up * std::cos(a)) * v;
  }
  const double limit = std::min(90., std::max(0., 124. - c.view_height * across));
  for (int i : {0, 2}) c.target[i] = std::clamp(c.target[i], -limit, limit);
}

struct Options {
  int each = 2048, frames = 0, bench = 0, samples = -1;
  double start = 0;
  Point travel{};
  std::string shot, video;
  bool validate = false, pan = false, smoke = false;
  float zoom = 0;
  Screen screen;
  Controls ui;
  Options(int argc, char** argv) {
    bool headingSet = false;
    for (int i = 1; i < argc; i++) {
      const std::string_view arg = argv[i];
      auto value = [&]() -> std::string {
        if (++i >= argc) throw std::runtime_error("Missing argument");
        return argv[i];
      };
      if (arg == "--travel") {
        travel.x = std::stof(value());
        travel.z = std::stof(value());
      } else if (arg == "--each")
        each = std::stoi(value());
      else if (arg == "--size") {
        screen.w = std::stoi(value());
        screen.h = std::stoi(value());
      } else if (arg == "--heading") {
        screen.cam.heading = std::stoi(value()) & 7;
        headingSet = true;
      } else if (arg == "--at") {
        screen.cam.target[0] = std::stod(value());
        screen.cam.target[2] = std::stod(value());
      } else if (arg == "--spp")
        samples = std::stoi(value());
      else if (arg == "--zoom")
        zoom = std::stof(value());
      else if (arg == "--time")
        start = std::stod(value());
      else if (arg == "--frames")
        frames = std::stoi(value());
      else if (arg == "--bench")
        bench = std::stoi(value());
      else if (arg == "--shot")
        shot = value();
      else if (arg == "--video")
        video = value();
      else if (arg == "--validate")
        validate = true;
      else if (arg == "--pan")
        pan = true;
      else if (arg == "--smoke")
        smoke = true;
      else if (arg == "--no-hud")
        ui.show = false;
      else if (arg == "--paused")
        ui.paused = true;
      else if (arg == "--speed")
        ui.speed = std::stof(value());
      else
        throw std::runtime_error("Unknown option " + std::string(arg));
    }
    if (!headingSet && each < 8192) screen.cam.heading = 1;
    if (samples < -1 || samples > 64) throw std::runtime_error("Invalid path count");
    if (bench < 0 || frames < 0 || (bench && video == "-"))
      throw std::runtime_error("Invalid benchmark or capture");
    if (!std::isfinite(screen.cam.target[0]) || !std::isfinite(screen.cam.target[2]))
      throw std::runtime_error("Invalid camera target");
    if (screen.w < 640 || screen.h < 360 || screen.w > 7680 || screen.h > 4320 || start < 0 || start > 600 ||
        !std::isfinite(start) || !std::isfinite(ui.speed) || ui.speed < .125f || ui.speed > 2 ||
        !std::isfinite(zoom) || (zoom != 0 && (zoom < 3 || zoom > 119)))
      throw std::runtime_error("Invalid size, speed or time");
  }
};

int run(Options o) {
  auto boot = Clock::now();
  const bool pipe = o.video == "-";
  if (pipe) platform::binaryOutput();
  FILE* log = pipe ? stderr : stdout;
  auto& s = o.screen;
  auto& ui = o.ui;
  Battle sim(o.each);
  if (!o.zoom) {
    const auto old = s.cam;
    frameArmies(s, sim);
    s.cam.target[0] = old.target[0];
    s.cam.target[2] = old.target[2];
  } else
    s.cam.view_height = o.zoom;
  bool interactive = o.smoke || (o.shot.empty() && o.video.empty() && !o.bench);
  std::unique_ptr<Window> window;
  if (interactive) {
    window = std::make_unique<Window>(Window::Options{s.w, s.h, o.smoke});
    window->title("Hearth & Levy  |  Preparing the battlefield");
    s.w = window->size().w;
    s.h = window->size().h;
  }
  iso_engine_desc d = ISO_INIT(iso_engine_desc);
  d.width = s.w;
  d.height = s.h;
  d.window = window ? window->surface() : nullptr;
  if (o.validate) d.flags = ISO_ENGINE_VALIDATE;
  d.log = [](void*, iso_log_level level, const char* message) {
    if (level != ISO_LOG_INFO || std::string_view(message).find("threads") != std::string_view::npos)
      std::fprintf(stderr, "%s\n", message);
  };
  iso_engine* engine = nullptr;
  check(iso_engine_create(&d, &engine));
  const std::unique_ptr<iso_engine, decltype(&iso_engine_destroy)> owner(engine, iso_engine_destroy);
  iso_frame frame = ISO_INIT(iso_frame);
  frame.camera = s.cam;
  frame.sun_elevation = .445f;
  frame.sun_azimuth = -2.09f;
  Army army;
  iso_engine_info device = ISO_INIT(iso_engine_info);
  check(iso_engine_get_info(engine, &device));
  army.samples = o.samples < 0 ? (device.hardware_rays ? 2 : 0) : unsigned(o.samples);
  if (!o.video.empty()) ui.show = false;
  Hud hud;
  field(engine, frame, [] {
    pump();
    if (!open) throw std::runtime_error("Closed during load");
  });
  std::fprintf(log, "Field in %.2f s\n", elapsed(boot));
  std::fflush(stdout);
  if (window) window->title("Hearth & Levy  |  Battle     F1 - F6   Army size     Home   Overview");
  sim.advance(o.start);
  std::ofstream raw;
  if (!pipe && !o.video.empty()) {
    raw.open(o.video, std::ios::binary);
    if (!raw) throw std::runtime_error("Cannot open video output");
  }
  const auto pixels = [&](std::ostream& out) {
    std::vector<uint8_t> bytes(size_t(s.w) * s.h * 4);
    check(iso_read_pixels(engine, bytes.data(), bytes.size()));
    out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    if (!out) throw std::runtime_error("Capture write failed");
  };
  const int warm = interactive ? 6 : 96;
  const int frames = o.bench ? o.bench : o.frames > 0 ? o.frames : 1;
  auto last = Clock::now(), start = last;
  std::vector<double> wall, gpu, simTimes;
  std::vector<double> armyTimes;
  iso_stats stats = ISO_INIT(iso_stats);
  iso_crowd crowd{};
  iso_overlay overlay{};
  double sample = 0;
  int samples = 0;
  for (int i = -warm; open && (interactive || i < frames); i++) {
    const auto now = Clock::now();
    const double dt = std::min(.125, std::chrono::duration<double>(now - last).count());
    last = now;
    if (i == 0) start = now;
    if (interactive) {
      if (o.smoke && i >= 0) {
        const auto key = [&](int k) { window->send(Signal::KeyDown, k); };
        const auto mouse = [&](Signal type, int x, int y) { window->send(type, 0, {float(x), float(y)}); };
        switch (i) {
          case 0:
            key(Key::Space);
            break;
          case 1:
            mouse(Signal::LeftDown, 5, 5);
            mouse(Signal::LeftUp, s.w - 5, s.h - 5);
            break;
          case 2:
            if (!ui.paused || sim.selected() < 1) throw std::runtime_error("Box selection failed");
            mouse(Signal::RightDown, s.w / 3, s.h / 2);
            break;
          case 3:
            if (ui.message != "Move into formation") throw std::runtime_error("Move failed");
            key('2');
            key('H');
            break;
          case 4:
            if (ui.message != "Hold position") throw std::runtime_error("Hold failed");
            key('F');
            mouse(Signal::LeftDown, s.w / 2, s.h / 2);
            break;
          case 5:
            if (ui.message != "Attack move") throw std::runtime_error("Attack move failed");
            key('E');
            key(Key::Plus);
            key('4');
            key('C');
            key(Key::Space);
            break;
          case 6:
            if (ui.paused || sim.selected() != sim.alive[0] || ui.message != "Charge" || ui.speed != 2)
              throw std::runtime_error("Charge or speed failed");
            key('R');
            key('1');
            window->resize(s.w + 88, s.h + 72);
            break;
          case 12:
            if (!sim.selected() || sim.selected() >= sim.each) throw std::runtime_error("Wing selection failed");
            std::puts("Window input and resize passed");
            open = false;
            break;
        }
      }
      pump();
      input(engine, *window, s, ui, sim, float(dt));
      if (!open) break;
      if (window->minimised()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        continue;
      }
      ui.flash = std::max(0.f, ui.flash - float(dt));
    }
    const auto before = Clock::now();
    if (i >= 0 && !ui.paused) sim.advance(ui.speed * (interactive ? dt : 1. / 60));
    if (i >= 0) {
      s.cam.target[0] += o.travel.x / 60.;
      s.cam.target[2] += o.travel.z / 60.;
    }
    if (o.pan && i >= 0) {
      // A repeatable tracking move contained within the loaded terrain.
      double angle = s.cam.heading * pi / 4;
      double span =
          s.cam.view_height * .5 * (std::abs(std::cos(angle)) * s.w / s.h + std::abs(std::sin(angle)) * 1.7321);
      double limit = std::max(0., 124. - span);
      s.cam.target[0] = std::clamp(s.cam.target[0] + .0375, -limit, limit);
    }
    s.cam.target[1] = heightAt(float(s.cam.target[0]), float(s.cam.target[2])) + .83;
    frame.camera = s.cam;
    frame.time = sim.time();
    frame.marker_radius = 1.f;
    frame.marker_position[0] = ui.mark.x;
    frame.marker_position[1] = ui.mark.z;
    frame.marker_strength =
        (ui.message == "Attack move" || ui.message == "Move into formation") ? std::min(1.f, ui.flash * 2) : 0;
    if (i >= -2) crowd = army.pose(sim, s.cam, s.w, s.h);
    overlay = hud.draw(sim, s, ui);
    const double game = elapsed(before) * 1000;
    frame.crowd = i >= -2 ? &crowd : nullptr;
    frame.overlay = overlay.count ? &overlay : nullptr;
    check(iso_render(engine, &frame, nullptr));
    check(iso_get_stats(engine, &stats));
    if (i >= 0) {
      if (o.bench) {
        iso_timing timings[64];
        uint32_t count;
        check(iso_get_timings(engine, timings, 64, &count));
        for (uint32_t k = 0; k < count; k++)
          if (std::string_view(timings[k].name) == "crowd") armyTimes.push_back(timings[k].milliseconds);
        wall.push_back(elapsed(now) * 1000);
        gpu.push_back(stats.gpu_milliseconds);
        simTimes.push_back(game);
      }
      if (!o.video.empty()) pixels(pipe ? std::cout : raw);
      sample += dt;
      ++samples;
      if (sample > .3) {
        ui.fps = float(samples / sample);
        sample = 0;
        samples = 0;
      }
      ui.gpu = stats.gpu_milliseconds;
    }
  }
  const double seconds = elapsed(start);
  if (!o.shot.empty()) {
    std::ofstream out(o.shot, std::ios::binary);
    pixels(out);
  }
  if (o.bench) {
    const auto report = [](const char* name, std::vector<double>& values) {
      std::ranges::sort(values);
      std::printf("%s ms median %.3f p95 %.3f max %.3f\n", name, values[values.size() / 2],
                  values[values.size() * 95 / 100], values.back());
    };
    report("Frame", wall);
    report("Game", simTimes);
    report("GPU", gpu);
    if (!armyTimes.empty()) report("Crowd GPU", armyTimes);
    std::printf("%d frames in %.3f s, %.2f fps\n", frames, seconds, frames / seconds);
  }
  std::fprintf(log, "Crowd paths %u spp, %d severances, %zu wounds, %u pieces\n", army.samples, sim.severances,
               sim.wounds.size(), crowd.piece_count);
  iso_engine_info info = ISO_INIT(iso_engine_info);
  check(iso_engine_get_info(engine, &info));
  std::fprintf(log,
               "%dx%d | %d soldiers | %u submitted x %u triangles | alive %d/%d | %d hits %d blocks | %.2f GB | "
               "GPU %.3f ms\n",
               s.w, s.h, o.each * 2, crowd.count, crowd.index_count / 3, sim.alive[0], sim.alive[1], sim.hits,
               sim.blocks, info.memory_used / 1.e9, stats.gpu_milliseconds);
  return 0;
}
}  // namespace battle
int start(int argc, char** argv) {
  const std::vector<std::string_view> args(argv + 1, argv + argc);
  const auto has = [&](std::initializer_list<std::string_view> names) {
    return std::ranges::find_first_of(args, names) != args.end();
  };
  if (has({"--help", "-h"})) {
    std::fputs(battle::usage, stdout);
    return 0;
  }
  if (has({"--version"})) {
    std::puts("Hearth & Levy " GAME_VERSION);
    return 0;
  }
  if (const auto screen = std::ranges::find(args, "--screen"); screen != args.end()) {
    const auto name = screen + 1 != args.end() ? screen[1] : "";
    return name == "town" || name == "lobby" ? battle::rts::playTown(argc, argv) : battle::rts::inspectCharacters(argc, argv);
  }
  // These open the fighters' sandbox. Everything else belongs to the game.
  if (has({"--each", "--travel", "--frames", "--bench", "--shot", "--video", "--pan", "--smoke"}) &&
      !has({"--host", "--join", "--data", "--card"}))
    return battle::run(battle::Options(argc, argv));
  return battle::rts::playTown(argc, argv);
}
int main(int argc, char** argv) {
  battle::platform::joinConsole();
  try {
    return start(argc, argv);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
  }
}
