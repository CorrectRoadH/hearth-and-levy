#include "first_person.hpp"
#include "terrain.hpp"

namespace battle::rts {
namespace {
int button(UINT code) {
  switch (code) {
  case 'W':
    return drive::Forward;
  case 'A':
    return drive::Left;
  case 'S':
    return drive::Back;
  case 'D':
    return drive::Right;
  case 'E':
    return drive::Use;
  case 'F':
    return drive::Personal;
  case VK_SHIFT:
    return drive::Sprint;
  case VK_LBUTTON:
    return drive::Attack;
  case VK_RBUTTON:
    return drive::Guard;
  }
  return 0;
}
} // namespace

void FirstPerson::releaseMouse() {
  if (!captured)
    return;
  RAWINPUTDEVICE mouse{1, 2, RIDEV_REMOVE, nullptr};
  RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
  RemovePropW(window, L"iso.relative");
  ClipCursor(nullptr);
  if (GetForegroundWindow() == window)
    SetCursorPos(savedMouse.x, savedMouse.y);
  SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
  captured = false;
}
void FirstPerson::captureMouse() {
  if (!window || GetForegroundWindow() != window)
    return;
  if (!captured) {
    RAWINPUTDEVICE mouse{1, 2, 0, window};
    if (!RegisterRawInputDevices(&mouse, 1, sizeof(mouse))) {
      session.message("Mouse capture failed. Returned to town.");
      stop();
      return;
    }
    GetCursorPos(&savedMouse);
    SetPropW(window, L"iso.relative", window);
    SetCursor(nullptr);
    captured = true;
  }
  RECT rect;
  if (GetClientRect(window, &rect) && rect.right > 0 && rect.bottom > 0) {
    MapWindowPoints(window, nullptr, reinterpret_cast<POINT *>(&rect), 2);
    ClipCursor(&rect);
  }
}

void FirstPerson::reset() {
  if (active() && session.mode == Mode::Local)
    session.speed = oldSpeed;
  releaseMouse();
  screen.subject = 0;
  screen.sway = {};
  screen.lens.vertical_fov = 0;
  screen.brace = screen.dash = 0;
  keys = requested = 0;
  last = -1;
  since = wait = 0;
  waiting = exiting = overrideLook = false;
}

void FirstPerson::request(int id) {
  if (active() || waiting || !session.ledger() || !session.ledger()->find(id))
    return;
  if (!available) {
    session.message("First person requires hardware ray tracing.");
    return;
  }
  if (session.paused) {
    session.message("Resume the town to enter first person.");
    return;
  }
  if (session.world->finished() || session.ledger()->control.resident)
    return;
  requested = id;
  waiting = true;
  wait = 0;
  session.command({Verb::Possess, 0, id});
}
void FirstPerson::look(float angle, float elevation) {
  yaw = std::remainder(angle, 2 * pi);
  pitch = std::clamp(elevation, -drive::pitchLimit, drive::pitchLimit);
  overrideLook = true;
}

void FirstPerson::send() {
  if (!active() || session.paused || exiting)
    return;
  session.command({Verb::Direct, keys, screen.subject, {yaw, pitch}});
  last = session.world->tick;
}
void FirstPerson::stop() {
  if (exiting)
    return;
  releaseMouse();
  keys = 0;
  exiting = true;
  if (session.world)
    session.command({Verb::Relinquish, 0, screen.subject ? screen.subject : requested});
}

bool FirstPerson::input(const Input &e) {
  if (!active() && !waiting)
    return false;
  if (e.event == WM_KILLFOCUS || (e.event == WM_KEYDOWN && (e.key == 'V' || e.key == VK_ESCAPE))) {
    stop();
    return true;
  }
  if (!active() || exiting)
    return true;
  if (e.event == WM_KEYDOWN && e.key == VK_TAB)
    return false;
  if (e.event == WM_KEYDOWN && e.key == VK_SPACE && session.authority()) {
    session.pause(!session.paused);
    if (!session.paused)
      send();
    return true;
  }
  if (e.event == WM_INPUT) {
    float dx = -.00216f * e.at.x, dy = -.00216f * e.at.z;
    yaw = std::remainder(yaw + dx, 2 * pi);
    pitch = std::clamp(pitch + dy, -drive::pitchLimit, drive::pitchLimit);
    screen.sway.x = std::clamp(screen.sway.x - dx * .069f, -.028f, .028f);
    screen.sway.z = std::clamp(screen.sway.z - dy * .064f, -.023f, .023f);
    return true;
  }
  bool down = e.event == WM_KEYDOWN || e.event == WM_LBUTTONDOWN || e.event == WM_RBUTTONDOWN;
  bool up = e.event == WM_KEYUP || e.event == WM_LBUTTONUP || e.event == WM_RBUTTONUP;
  if (!up && !down)
    return true;
  UINT key = e.event == WM_KEYUP || e.event == WM_KEYDOWN           ? UINT(e.key)
             : e.event == WM_LBUTTONDOWN || e.event == WM_LBUTTONUP ? VK_LBUTTON
                                                                    : VK_RBUTTON;
  int mask = button(key);
  if (!mask)
    return true;
  const int before = keys;
  if (down) {
    if (mask & (drive::Personal | drive::Use))
      keys &= ~(drive::Personal | drive::Use);
    keys |= mask;
  } else
    keys &= ~mask;
  if (keys != before)
    send();
  return true;
}

bool FirstPerson::update(float dt) {
  auto *t = session.ledger();
  // Relinquish is processed on the next host tick. Restore the RTS and
  // mouse immediately, even if that tick is suspended by a pause. Ignore
  // a late acknowledgement after focus loss until the user requests it.
  if (!active() && !waiting)
    return false;
  if (exiting || !t || session.world->finished() ||
      (t->control.resident && (t->control.resident != requested || !session.world->valid(requested)))) {
    reset();
    return false;
  }
  if (!t->control.resident) {
    if (active() || (wait += dt) > 2.f)
      reset();
    return false;
  }
  const auto &w = *session.world;
  const auto &u = w.objects[t->control.resident];
  if (!active()) {
    oldSpeed = session.speed;
    if (session.mode == Mode::Local)
      session.speed = 1;
    screen.subject = u.id;
    waiting = false;
    if (!overrideLook) {
      yaw = u.angle;
      pitch = -.1f;
    }
    since = 0;
  }
  if (!exiting) {
    captureMouse();
    if (last != w.tick)
      send();
  }
  since += dt;
  const float a = session.alpha;
  const float pace = std::min(1.f, distance(u.p, u.prev) * tickRate / 3.18f);
  const float gait = u.gait - distance(u.p, u.prev) * (1 - a) * 4.31f;
  const float anim = std::max(0.f, w.tick - 1 + a);
  const float aim = u.kind == Kind::Bowman && u.stance == Stance::WindUp ? ease(exertion(u, anim)) : 0;
  float dtSafe = std::clamp(dt, 0.f, .07f);
  auto damp = [&](float from, float to, float rate) {
    return std::lerp(from, to, 1 - std::exp(-rate * dtSafe));
  };
  screen.brace = damp(screen.brace, u.stance == Stance::Guard || u.stance == Stance::Bash ? 1.f : 0.f, 20);
  screen.dash = damp(screen.dash, u.stance == Stance::Sprint ? 1.f : 0.f, 11);
  screen.sway = screen.sway * std::exp(-dtSafe * 13.f);
  auto &lens = screen.lens;
  // Rotation follows raw mouse input every display frame. Only the
  // acknowledged body moves the eye, with a sub-tick stride for head motion.
  const Point p = u.prev + (u.p - u.prev) * a;
  const float stride = pace * (1 - aim) * .012f;
  auto eye = p + right(drive::forward(yaw)) * (stride * std::sin(gait));
  lens.eye[0] = eye.x;
  lens.eye[2] = eye.z;
  lens.eye[1] =
      heightAt(p.x, p.z) + eyeHeight(u) - stride * std::cos(2 * gait) + .0028f * std::sin(anim * .086f);
  lens.yaw = yaw;
  lens.pitch = pitch;
  float fov = 1.155f + .05f * screen.dash - .165f * aim;
  lens.vertical_fov = lens.vertical_fov > 0 ? damp(lens.vertical_fov, fov, 13) : fov;
  return true;
}
} // namespace battle::rts
