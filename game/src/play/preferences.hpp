#pragma once
#include "platform/input.hpp"
#include <array>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace battle {
// Keys differ between the town seen from above and one resident's eyes.
enum Scope { InTown = 1, InPerson = 2, Anywhere = 3 };
enum class Topic { View, Town, Orders, Person };
struct Binding {
  std::string_view id, label;
  int usual;
  Scope scope;
  Topic topic;
};
std::span<const Binding> bindings();
// As written on the key, for example "Page up".
std::string_view keyName(int key);
// Escape, Enter, arrows, Ctrl, Alt, digits for groups and similar keys keep
// their meaning, so that no choice of keys can lock a player out.
bool bindable(int key, Scope scope);

// A named mix of the three options that cost the graphics card most.
struct Quality {
  std::string_view name;
  int detail, samples, eyeSamples;
};
inline constexpr std::array qualities{Quality{"Low", 60, 1, 1}, Quality{"Medium", 80, 1, 2}, Quality{"High", 100, 2, 3},
                                      Quality{"Ultra", 100, 4, 6}};
inline constexpr std::array frameLimits{0, 30, 60, 90, 120, 144, 165, 240};

// What a player chose for this computer. None of it changes a match.
struct Preferences {
  enum class Edges { Off, Fullscreen, Always };

  bool fullscreen = false, maximised = false, vsync = true;
  int width = 0, height = 0;  // of the window, zero for one that suits the display
  int frameLimit = 0;         // per second, zero for none
  std::string card;           // empty for the strongest one
  int detail = 100;           // percent of the resolution in which light is traced
  int samples = 2, eyeSamples = 3;

  std::string language;  // such as "zh-CN", empty for that of the system
  int scale = 100;       // percent, of the interface
  bool hints = true, calm = false, distinct = false;

  int look = 100;  // percent
  bool invert = false;
  int fieldOfView = 61;  // degrees from top to bottom
  int pan = 100;         // percent
  Edges edges = Edges::Fullscreen;

  std::string name = "Player", address = "127.0.0.1:27770";
  int faction = 0;
  int rivals = 1;    // Easy, Normal or Hard, in games on this computer
  int autosave = 5;  // minutes, zero for none
  bool pauseAway = true;

  Preferences();
  bool operator==(const Preferences&) const = default;
  // Leaves out what a file lacks and what it holds in excess or in error.
  static Preferences read(const std::filesystem::path& file);
  bool write(const std::filesystem::path& file) const;

  int quality() const;  // place in `qualities`, or -1
  void quality(int place);

  int key(int binding) const { return keys[size_t(binding)]; }
  // Gives a key to an action. An action that had it before gets the other key in exchange. False if that
  // cannot be.
  bool bind(int binding, int key);
  void usualKeys();
  // The usual key of whatever was put on this one, or zero if it does nothing now.
  int meaning(int key, Scope scope) const;
  // Replaces the usual keys in square brackets by the chosen ones: "Orders   [B]".
  std::string spell(std::string_view text, Scope scope) const;

 private:
  static constexpr size_t most = 64;
  std::array<int, most> keys{};
  template <typename Self, typename Visit>
  static void each(Self& self, Visit&& visit);
};

// On the first start, looks for the best quality that the graphics card can keep up with. The lobby
// shows how fast it is: a large town takes about twice as long there, the view on foot up to four times.
class QualityTrial {
 public:
  explicit QualityTrial(Preferences& chosen);
  // Takes the time that the card spent on a frame of the lobby. True once the choice stands.
  bool judge(float milliseconds);
  bool lowered() const { return steps > 0; }

 private:
  Preferences& chosen;
  Quality now;
  std::array<float, 15> times{};
  int frame = 0, steps = 0;
};
}  // namespace battle
