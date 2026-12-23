#pragma once
#include "input.hpp"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace battle {
// One native window. Every platform reports the same events, and the hidden
// input checks travel through the same code as a player's keyboard and mouse.
class Window {
 public:
  struct Extent {
    int w = 0, h = 0;
  };
  struct Options {
    int w = 0, h = 0;  // zero chooses a size that suits the display
    bool hidden = false, fullscreen = false, maximised = false;
  };
  explicit Window(const Options& options);
  ~Window();
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  void* surface() const;  // for iso_engine_desc
  Extent size() const;    // of the drawable area, empty while minimised
  Extent restored() const;  // of the ordinary window behind a fullscreen or maximised one
  Extent display() const;   // of the whole screen that shows the window
  bool minimised() const;
  bool maximised() const;
  bool fullscreen() const;
  bool focused() const;
  void fullscreen(bool on);
  void resize(int w, int h);
  void title(std::string_view text);
  // Hides and holds the pointer. Its travel then arrives as Signal::Look.
  bool look(bool on);
  // Where the pointer is, unless it is elsewhere or another program is in use.
  std::optional<Point> pointer() const;
  // Lets the pointer rest against an edge that has another screen behind it.
  void confine(bool on);
  std::string clipboard() const;
  void clipboard(std::string_view text);
  // Runs while the system holds the window, for example as the player drags
  // its border, so that a host keeps the match going for everyone else.
  void whileHeld(std::function<void()> work);
  void send(Signal event, int key, Point at = {});

  struct Native;

 private:
  std::unique_ptr<Native> native;
};
}  // namespace battle
