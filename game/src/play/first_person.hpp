#pragma once
#include "rts/app.hpp"
#include "rts/session.hpp"

namespace battle::rts {
class FirstPerson {
public:
  FirstPerson(Session &game, Screen &surface) : session(game), screen(surface) {}
  ~FirstPerson() { releaseMouse(); }
  void configure(HWND handle, bool hardware) {
    window = handle;
    available = hardware;
  }
  void request(int id);
  void look(float yaw, float pitch);
  void reset();
  bool update(float dt);
  bool input(const Input &, bool hud = true);
  int counter() const { return counterSite; }
  int selection() const { return counterIndex; }
  bool supported() const { return available; }
  bool active() const { return screen.subject != 0; }
  float elapsed() const { return since; }

private:
  Session &session;
  Screen &screen;
  HWND window = nullptr;
  bool available = false, captured = false, waiting = false, exiting = false, overrideLook = false;
  POINT savedMouse{};
  float yaw = 0, pitch = 0, oldSpeed = 1, since = 0, wait = 0;
  int last = -1, requested = 0;
  int keys = 0, counterSite = 0, counterIndex = 0;
  bool counterInput(const Input &e);
  void send();
  void stop();
  void captureMouse();
  void releaseMouse();
};
} // namespace battle::rts
