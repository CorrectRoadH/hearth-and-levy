#pragma once
#include "platform/window.hpp"
#include "preferences.hpp"
#include <iso/iso.h>
#include <chrono>

namespace battle {
// Carries out what the player chose for the window and the picture, notes
// what the player does to the window itself, and keeps the file current.
class Display {
 public:
  // An empty path keeps the choices to this run.
  Display(Window& window, iso_engine* engine, Preferences& chosen, std::filesystem::path file);
  ~Display();
  void update();
  // Holds back a frame that comes sooner than the chosen limit allows.
  void pace();

 private:
  using Clock = std::chrono::steady_clock;
  Window& window;
  iso_engine* engine;
  Preferences& chosen;
  Preferences saved, seen;
  std::filesystem::path file;
  Clock::time_point changed = Clock::now(), frame = changed;
  int vsync = -1, detail = -1;
  bool asked = false, covered = false;
};
}  // namespace battle
