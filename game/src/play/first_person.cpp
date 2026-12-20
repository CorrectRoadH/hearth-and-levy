#include "first_person.hpp"
#include "counter.hpp"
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
  case 'Q':
    return drive::Thrust;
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
    session.rate(oldSpeed);
  releaseMouse();
  screen.subject = 0;
  screen.sway = {};
  screen.lens.vertical_fov = 0;
  screen.brace = screen.dash = 0;
  keys = requested = counterSite = counterIndex = 0;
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
  counterSite = counterIndex = 0;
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
  keys = counterSite = counterIndex = 0;
  exiting = true;
  if (session.world)
    session.command({Verb::Relinquish, 0, screen.subject ? screen.subject : requested});
}

bool FirstPerson::counterInput(const Input &e) {
  const bool down = e.event == WM_KEYDOWN;
  if (!counterSite && !(down && e.key == 'R'))
    return false;
  if (down && (e.key == VK_ESCAPE || (counterSite && e.key == 'R'))) {
    counterSite = 0;
    return true;
  }
  if ((down &&
       (e.key == VK_TAB || e.key == VK_SPACE ||
        (button(UINT(e.key)) & ~(drive::Use | drive::Personal | drive::Thrust)))) ||
      e.event == WM_LBUTTONDOWN || e.event == WM_RBUTTONDOWN) {
    counterSite = 0;
    return false;
  }
  bool cycle = e.event == WM_MOUSEWHEEL || (down && (e.key == VK_LEFT || e.key == VK_RIGHT));
  bool action = down && (e.key == 'E' || e.key == 'F' || e.key == 'Q');
  if (!cycle && !action && !(down && e.key == 'R'))
    return false;
  const auto *t = session.ledger();
  if (!t || session.paused || keys || !session.world->valid(screen.subject)) {
    counterSite = 0;
    return true;
  }
  const auto &w = *session.world;
  const auto &u = w.objects[screen.subject];
  const int site = counterAt(w, *t, u, yaw, pitch);
  if (down && e.key == 'R') {
    counterSite = site;
    counterIndex = 0;
    return true;
  }
  if (site != counterSite) {
    counterSite = 0;
    return true;
  }
  const auto page = counterPage(w, *t, u, site, counterIndex);
  if (cycle) {
    bool prev = down ? e.key == VK_LEFT : GET_WHEEL_DELTA_WPARAM(e.key) > 0;
    counterIndex = (page.index + (prev ? page.count - 1 : 1)) % page.count;
  } else if (auto next = page.jump(int(e.key)); next >= 0) {
    counterIndex = next;
  } else if (auto *command = page.order(int(e.key))) {
    // Align the host's most recent input with the reticle, even for a turn
    // and a purchase arriving in the same TCP batch.
    send();
    session.command(*command);
  }
  return true;
}

bool FirstPerson::input(const Input &e, bool hud) {
  if (!active() && !waiting)
    return false;
  if (!hud)
    counterSite = 0;
  if (active() && !exiting && hud && session.ledger() && !session.ledger()->hero.outlaw && counterInput(e))
    return true;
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
  if (session.world->valid(screen.subject) && session.world->objects[screen.subject].inside) {
    if (e.event == WM_KEYDOWN && e.key == 'E' && !session.paused) {
      if (const auto *t = session.ledger())
        if (const auto *r = t->find(screen.subject))
          session.command(
              counterOrder(*t, *r, session.world->objects[screen.subject].inside, CounterAction::Leave));
    }
    return true;
  }
  if (e.event == WM_INPUT) {
    float dx = -.00184f * e.at.x, dy = -.00184f * e.at.z;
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
      session.rate(1);
    screen.subject = u.id;
    waiting = false;
    if (!overrideLook) {
      yaw = u.angle;
      pitch = -.1f;
    }
    since = 0;
  }
  if (u.inside) {
    keys = counterSite = counterIndex = 0;
    yaw = u.angle;
    pitch = -.09f;
  }
  if (counterSite && (t->hero.outlaw || session.paused || counterAt(w, *t, u, yaw, pitch) != counterSite))
    counterSite = 0;
  if (!exiting) {
    captureMouse();
    if (last != w.tick)
      send();
  }
  since += dt;
  const float a = session.alpha;
  const auto travel = u.lastStride.between(u.stride, a);
  const float pace = travel.amount * (.36f + .64f * travel.run);
  const float gait = travel.phase * 2 * pi;
  const float anim = std::max(0.f, w.tick - 1 + a);
  const float aim = u.bow() && u.stance == Stance::WindUp ? ease(exertion(u, anim)) : 0;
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
  // The feet always follow the shared clock. At fast-forward the eye
  // stabilises rather than shaking four times as hard on each step.
  const float calm = 1 / std::max(1.f, session.speed);
  const float stride = pace * (1 - aim) * .013f * calm;
  const float contactAge = anim - u.swing - contactTick(u);
  const float bind = striking(u.stance) && u.checked ? wave(contactAge,0,1.3f,5.2f) : 0.f;
  const float impact = wave(anim - u.stagger,0,1.55f,6.f);
  const float parry = wave(anim - u.parrying,0,1.12f,4.55f);
  auto eye = p + right(drive::forward(yaw)) * (stride * std::sin(gait));
  lens.eye[0] = eye.x;
  lens.eye[2] = eye.z;
  lens.eye[1] =
      heightAt(p.x, p.z) + eyeHeight(u) - stride * std::cos(2 * gait) + .0028f * std::sin(anim * .086f)
      - (.027f * impact + .011f * parry) * calm;
  lens.yaw = yaw;
  lens.pitch = pitch + (.015f * impact + .012f * bind - .007f * parry) * calm;
  float fov = 1.058f + .055f * screen.dash - .17f * aim;
  lens.vertical_fov = lens.vertical_fov > 0 ? damp(lens.vertical_fov, fov, 13) : fov;
  return true;
}
} // namespace battle::rts
