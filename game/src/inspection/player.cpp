#include "catalogue.hpp"
#include "ui/i18n.hpp"
#include <cctype>
#include <format>
#include <stdexcept>

namespace battle::rts {
using namespace catalogue;
namespace {
constexpr double speeds[]{.25, .5, 1};
constexpr int count = int(std::size(clips));
int frames(int index) { return std::max(60, clips[index].frames); }
} // namespace
MotionPlayer::MotionPlayer(std::string_view name, bool stop, double time) : paused(stop) {
  while (selected < count && clips[selected].name != name)
    ++selected;
  if (selected == count)
    throw std::runtime_error("Unknown motion clip.");
  cursor = std::fmod(time * 60, frames(selected));
}
void MotionPlayer::input(const Input &ev) {
  auto k = ev.value;
  if (ev.event == InputEvent::Wheel) {
    zoom = std::clamp((zoom ? zoom : 3.85f) * (k > 0 ? .86f : 1.163f), .7f, 10.f);
    return;
  }
  if (ev.event == InputEvent::MouseMove || ev.event == InputEvent::LeftDown) {
    mouse = canvas.ui(ev.at);
    if (!hud)
      return;
    if (ev.event == InputEvent::LeftDown || (ev.value & Mod::LeftButton)) {
      if (track.has(mouse)) {
        paused = true;
        cursor = std::round((mouse.x - track.x) / track.w * (frames(selected) - 1));
        return;
      }
      if (ev.event == InputEvent::LeftDown)
        for (auto &[box, key] : buttons)
          if (box.has(mouse)) {
            input({InputEvent::KeyDown, key, {}});
            return;
          }
    }
    return;
  }
  if (ev.event != InputEvent::KeyDown)
    return;
  auto choose = [&](int n) {
    selected = (n + count) % count;
    cursor = 0;
    last = -61;
    zoom = 0;
  };
  switch (k) {
  case KeyEscape:
    open = false;
    break;
  case KeyTab:
    hud = !hud;
    break;
  case KeySpace:
    paused = !paused;
    break;
  case 'D':
    depth = !depth;
    break;
  case 'S':
    rate = (rate + 1) % 3;
    break;
  case 'Q':
  case 'E':
    turn = (turn + (k == 'Q' ? 7 : 1)) & 7;
    break;
  case KeyUp:
  case KeyDown:
    choose(selected + (k == KeyUp ? -1 : 1));
    break;
  case 'B':
  case 'C':
    for (int i = 0; i < count; i++)
      if (std::string_view(clips[i].name) == (k == 'B' ? "bow" : "cut-right"))
        choose(i);
    break;
  case KeyLeft:
  case KeyRight:
    paused = true;
    cursor = (int(cursor) + (k == KeyLeft ? -1 : 1) + frames(selected)) % frames(selected);
    break;
  case KeyHome:
    paused = true;
    cursor = 0;
    break;
  case 'H':
    paused = true;
    cursor = std::round(contact * clips[selected].frames);
    break;
  }
}
iso_crowd MotionPlayer::sample(Actors &scene, Screen &s, iso_frame &frame, double dt) {
  auto &c = clips[selected];
  const auto kitNow = kit(c);
  if (!paused)
    cursor = std::fmod(cursor + 60 * dt * speeds[rate], frames(selected));
  int index = int(cursor);
  if (index < last)
    last = -61;
  s.cam.view_height = zoom ? zoom : c.study == Fall ? 5.6f : 3.85f;
  s.cam.heading = turn;
  s.cam.target[0] = s.cam.target[2] = 0;
  s.cam.target[1] = heightAt(0, 0) + (c.study == Fall ? .55 : 1.);
  frame.camera = s.cam;
  frame.debug_view = depth ? 6 : 0;
  frame.time = step * index;
  static const Fitting models;
  scene.begin();
  for (int j = 0; j < 2; j++) {
    auto &m = poses[j];
    if (last == -61) {
      m = Motion{};
      models.models[j].fit(m);
    }
    for (int i = last + 1; i <= index; ++i)
      prepare(m, c, i, j);
    catalogue::submit(scene, c, models.models[j], kitNow, m, float(frame.time));
  }
  last = index;
  return scene.finish();
}
iso_overlay MotionPlayer::draw(const Screen &screen) {
  using namespace ink;
  auto &g = canvas;
  g.begin(screen);
  buttons.clear();
  float x = g.width * .5f, y = g.height - 101;
  auto button = [&](Box b, std::string_view text, int key, bool active = false) {
    g.rect(b, active ? gold : b.has(mouse) ? 0x44575c : 0x1b292f);
    g.border(b, active || b.has(mouse) ? gold : line);
    g.text(b.centre().x, b.centre().z, i18n::tr(text), active ? dark : cream, Font::Bold, Aln::Middle);
    buttons.emplace_back(b, key);
  };
  g.fade({0, 0, g.width, 148}, 0x040809, .75f, true);
  g.panel({24, 24, 326, 76});
  g.mark(Mark::Swords, {64, 61}, 42, gold);
  g.label(105, 46, i18n::trf("MOTION   /   {:02} OF {:02}", selected + 1, count));
  std::string name = clips[selected].name;
  std::replace(name.begin(), name.end(), '-', ' ');
  name[0] = char(std::toupper(name[0]));
  g.text(104, 74, i18n::tr(name), cream, Font::Heading);
  button({x - 206, 38, 56, 44}, "<", KeyUp);
  button({x - 144, 38, 140, 44}, "Sword   C", 'C');
  button({x + 2, 38, 140, 44}, "Bow   B", 'B');
  button({x + 148, 38, 56, 44}, ">", KeyDown);
  button({g.width - 319, 38, 132, 44}, "Depth   D", 'D', depth);
  button({g.width - 181, 38, 151, 44}, "Turn   Q / E", 'E');
  g.fade({0, g.height - 167, g.width, 167}, 0x040809, .72f, true, true);
  g.panel({x - 656, y - 16, 1312, 80});
  button({x - 640, y, 67, 46}, "-1", KeyLeft);
  button({x - 567, y, 106, 46}, paused ? "Play" : "Pause", KeySpace);
  button({x - 455, y, 67, 46}, "+1", KeyRight);
  button({x - 382, y, 88, 46}, std::array{"0.25x", "0.5x", "1x"}[rate], 'S');
  track = {x - 270, y, 632, 46};
  float pos = track.x + track.w * int(cursor) / (frames(selected) - 1);
  g.rect({track.x, y + 21, track.w, 4}, line);
  g.rect({track.x, y + 21, pos - track.x, 4}, gold);
  g.disc({pos, y + 23}, 8, gold);
  g.text(x + 388, y + 23, std::format("{:03} / {:03}", int(cursor) + 1, frames(selected)), cream, Font::Bold);
  if (clips[selected].study == Study::Attack || clips[selected].study == Deflect)
    button({x + 492, y, 148, 46}, "Contact   H", 'H');
  else
    g.label(x + 558, y + 23, "60 FPS", brass, Aln::Middle);
  g.text(x, y - 39,
         i18n::tr("UP / DOWN   Clip        LEFT / RIGHT   Frame        SPACE   Play        S   Speed        TAB   "
                  "Hide        ESC   Exit"),
         cream, Font::Label, Aln::Middle);
  return g.finish();
}
} // namespace battle::rts
