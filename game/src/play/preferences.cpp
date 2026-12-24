#include "preferences.hpp"
#include <algorithm>
#include <charconv>
#include <format>
#include <fstream>
#include <system_error>

namespace battle {
namespace {
using enum Topic;
constexpr Binding table[]{
    {"camera-up", "Move up", 'W', InTown, View},
    {"camera-left", "Move left", 'A', InTown, View},
    {"camera-down", "Move down", 'S', InTown, View},
    {"camera-right", "Move right", 'D', InTown, View},
    {"turn-left", "Turn left", 'Q', InTown, View},
    {"turn-right", "Turn right", 'E', InTown, View},
    {"town-centre", "Go to the town centre", Key::Home, InTown, View},
    {"follow", "Follow a resident", 'F', InTown, View},
    {"step-in", "First person and back", 'V', Anywhere, View},
    {"interface", "Show or hide the interface", Key::Tab, Anywhere, View},
    {"pause", "Pause or resume", Key::Space, Anywhere, View},
    {"slower", "Slower", Key::Minus, Anywhere, View},
    {"faster", "Faster", Key::Plus, Anywhere, View},

    {"page-town", "Town", '1', InTown, Topic::Town},
    {"page-people", "People", '2', InTown, Topic::Town},
    {"page-work", "Work and pay", '3', InTown, Topic::Town},
    {"page-trade", "Trade", '4', InTown, Topic::Town},
    {"page-build", "Build", '5', InTown, Topic::Town},
    {"page-accounts", "Accounts", '6', InTown, Topic::Town},
    {"page-inventory", "Inventory", 'I', InTown, Topic::Town},
    {"page-clothing", "Clothing", '8', InTown, Topic::Town},
    {"page-skills", "Life skills", 'L', InTown, Topic::Town},
    {"page-homes", "Households", 'U', InTown, Topic::Town},
    {"page-trader", "Trade office", 'T', InTown, Topic::Town},
    {"errand", "Volunteer for an errand", 'J', Anywhere, Topic::Town},
    {"page-help", "Controls", '9', InTown, Topic::Town},

    {"orders", "Field orders", 'B', InTown, Orders},
    {"militia", "Raise a militia", 'M', InTown, Orders},
    {"release", "Stand down", 'R', InTown, Orders},
    {"halt", "Stop", 'X', InTown, Orders},
    {"patrol", "Patrol", 'P', InTown, Orders},
    {"hold", "Hold a position", 'H', InTown, Orders},
    {"watch", "Watch and war council", 'G', InTown, Orders},

    {"walk-forward", "Walk forward", 'W', InPerson, Person},
    {"walk-left", "Step left", 'A', InPerson, Person},
    {"walk-back", "Walk back", 'S', InPerson, Person},
    {"walk-right", "Step right", 'D', InPerson, Person},
    {"run", "Run", Key::Shift, InPerson, Person},
    {"work", "Work for the town", 'E', InPerson, Person},
    {"private", "Work for yourself", 'F', InPerson, Person},
    {"thrust", "Thrust and riposte", 'Q', InPerson, Person},
    {"inspect", "Inspect and recruit", 'R', InPerson, Person},
    {"journal", "Hero journal", 'B', InPerson, Person},
    {"camp", "Pitch camp", 'C', InPerson, Person},
    {"weapon", "Change weapon", 'G', InPerson, Person},
    {"club", "Shape a club", 'K', InPerson, Person},
    {"pouch", "Fill the pouch", 'P', InPerson, Person},
    {"outlaw", "Leave town", 'L', InPerson, Person},
};

struct Named {
  int key;
  std::string_view name;
};
constexpr Named special[]{
    {Key::Backspace, "Backspace"}, {Key::Tab, "Tab"},         {Key::Enter, "Enter"},     {Key::Shift, "Shift"},
    {Key::Control, "Ctrl"},        {Key::Alt, "Alt"},         {Key::Escape, "Esc"},      {Key::Space, "Space"},
    {Key::PageUp, "Page up"},      {Key::PageDown, "Page down"}, {Key::End, "End"},      {Key::Home, "Home"},
    {Key::Left, "Left"},           {Key::Up, "Up"},           {Key::Right, "Right"},     {Key::Down, "Down"},
    {Key::Insert, "Insert"},       {Key::Delete, "Delete"},   {Key::PadAdd, "Num +"},    {Key::PadSubtract, "Num -"},
    {Key::Semicolon, ";"},         {Key::Plus, "+"},          {Key::Comma, ","},         {Key::Minus, "-"},
    {Key::Period, "."},            {Key::Slash, "/"},         {Key::Grave, "`"},         {Key::LeftBracket, "["},
    {Key::Backslash, "\\"},        {Key::RightBracket, "]"},  {Key::Quote, "'"},
};
int keyNamed(std::string_view name) {
  for (int key = 1; key < Key::Count; ++key)
    if (keyName(key) == name)
      return key;
  return 0;
}
std::string_view trimmed(std::string_view text) {
  const auto blank = " \t\r";
  const auto from = text.find_first_not_of(blank);
  return from == text.npos ? std::string_view{} : text.substr(from, text.find_last_not_of(blank) - from + 1);
}
bool printable(std::string_view text) {
  return std::ranges::all_of(text, [](char c) { return c >= 32 && c < 127; });
}
// Two actions on one key would leave one of them out of reach.
bool consistent(std::span<const int> keys) {
  for (size_t i = 0; i < std::size(table); ++i) {
    if (keys[i] != table[i].usual && !bindable(keys[i], table[i].scope))
      return false;
    for (size_t j = 0; j < i; ++j)
      if (keys[i] == keys[j] && (table[i].scope & table[j].scope))
        return false;
  }
  return true;
}
}  // namespace

std::span<const Binding> bindings() { return table; }

std::string_view keyName(int key) {
  static const auto plain = [] {
    std::array<char, Key::Count> letters{};
    for (int c = 'A'; c <= 'Z'; ++c)
      letters[size_t(c)] = char(c);
    for (int c = '0'; c <= '9'; ++c)
      letters[size_t(c)] = char(c);
    return letters;
  }();
  static constexpr std::string_view functions[]{"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
  static constexpr std::string_view pad[]{"Num 0", "Num 1", "Num 2", "Num 3", "Num 4", "Num 5", "Num 6", "Num 7", "Num 8", "Num 9"};
  if (key <= 0 || key >= Key::Count)
    return {};
  if (plain[size_t(key)])
    return {&plain[size_t(key)], 1};
  if (key >= Key::F1 && key <= Key::F12)
    return functions[key - Key::F1];
  if (key >= Key::Pad0 && key <= Key::Pad0 + 9)
    return pad[key - Key::Pad0];
  const auto found = std::ranges::find(special, key, &Named::key);
  return found == std::end(special) ? std::string_view{} : found->name;
}

bool bindable(int key, Scope scope) {
  if (keyName(key).empty() || (key >= Key::F1 && key <= Key::F12) || key == '0' || key == Key::Pad0)
    return false;
  switch (key) {
    case Key::Escape: case Key::Enter: case Key::Control: case Key::Alt: case Key::Backspace:
    case Key::Left: case Key::Right: case Key::Up: case Key::Down: case Key::PadAdd: case Key::PadSubtract:
      return false;
    case Key::Shift: return scope == InPerson;  // extends selections in town
    case 'Y': case 'N': return false;           // votes
    default: break;
  }
  // An outlaw commands a band with these.
  return !(scope & InPerson) || key < '1' || key > '5';
}

Preferences::Preferences() { usualKeys(); }

void Preferences::usualKeys() {
  static_assert(std::size(table) <= most);
  for (size_t i = 0; i < std::size(table); ++i)
    keys[i] = table[i].usual;
}

template <typename Self, typename Visit>
void Preferences::each(Self& self, Visit&& visit) {
  visit("fullscreen", self.fullscreen);
  visit("maximised", self.maximised);
  visit("width", self.width, 0, 16384);
  visit("height", self.height, 0, 16384);
  visit("vsync", self.vsync);
  visit("frame-limit", self.frameLimit, 0, 1000);
  visit("graphics-card", self.card, 255);
  visit("resolution", self.detail, 50, 100);
  visit("rays-overhead", self.samples, 1, 8);
  visit("rays-first-person", self.eyeSamples, 1, 8);
  visit("language", self.language, 35);
  visit("interface-size", self.scale, 60, 100);
  visit("hints", self.hints);
  visit("reduced-motion", self.calm);
  visit("distinct-colours", self.distinct);
  visit("look-speed", self.look, 20, 300);
  visit("look-inverted", self.invert);
  visit("field-of-view", self.fieldOfView, 50, 85);
  visit("camera-speed", self.pan, 30, 300);
  visit("edge-scrolling", self.edges, 0, 2);
  visit("name", self.name, 18);
  visit("faction", self.faction, 0, 2);
  visit("rival-level", self.rivals, 0, 2);
  visit("last-address", self.address, 33);
  visit("autosave-minutes", self.autosave, 0, 60);
  visit("pause-in-background", self.pauseAway);
}

Preferences Preferences::read(const std::filesystem::path& file) {
  Preferences result;
  std::error_code error;
  if (file.empty() || !std::filesystem::is_regular_file(file, error) || std::filesystem::file_size(file, error) > 65536)
    return result;
  std::ifstream in(file, std::ios::binary);
  for (std::string line; std::getline(in, line);) {
    const auto cut = line.find('=');
    if (cut == line.npos || line.starts_with('#'))
      continue;
    const auto id = trimmed(std::string_view(line).substr(0, cut)), value = trimmed(std::string_view(line).substr(cut + 1));
    if (id.starts_with("key.")) {
      const auto found = std::ranges::find(table, id.substr(4), &Binding::id);
      if (const int key = keyNamed(value); found != std::end(table) && key && (bindable(key, found->scope) || key == found->usual))
        result.keys[size_t(found - table)] = key;
      continue;
    }
    each(result, [&]<typename T>(std::string_view name, T& into, int low = 0, int high = 1) {
      if (name != id)
        return;
      if constexpr (std::is_same_v<T, std::string>) {
        if (value.size() <= size_t(low) && printable(value))
          into = value;
      } else if constexpr (std::is_same_v<T, bool>) {
        if (value == "yes" || value == "no")
          into = value == "yes";
      } else {
        int number = 0;
        const auto [end, code] = std::from_chars(value.data(), value.data() + value.size(), number);
        if (code == std::errc{} && end == value.data() + value.size())
          into = T(std::clamp(number, low, high));
      }
    });
  }
  if (result.name.empty())
    result.name = "Player";
  if (!consistent(result.keys))
    result.usualKeys();
  return result;
}

bool Preferences::write(const std::filesystem::path& file) const {
  if (file.empty())
    return false;
  std::string text = "# Hearth & Levy\n";
  each(*this, [&]<typename T>(std::string_view name, const T& value, int = 0, int = 0) {
    if constexpr (std::is_same_v<T, std::string>)
      text += std::format("{} = {}\n", name, value);
    else if constexpr (std::is_same_v<T, bool>)
      text += std::format("{} = {}\n", name, value ? "yes" : "no");
    else
      text += std::format("{} = {}\n", name, int(value));
  });
  for (size_t i = 0; i < std::size(table); ++i)
    if (keys[i] != table[i].usual)
      text += std::format("key.{} = {}\n", table[i].id, keyName(keys[i]));
  // The old file stays whole until the new one is complete.
  std::error_code error;
  std::filesystem::create_directories(file.parent_path(), error);
  auto fresh = file;
  fresh += ".new";
  {
    std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
    out << text;
    out.close();
    if (!out)
      return false;
  }
  std::filesystem::rename(fresh, file, error);
  return !error;
}

int Preferences::quality() const {
  const auto found = std::ranges::find_if(
      qualities, [this](const Quality& q) { return q.detail == detail && q.samples == samples && q.eyeSamples == eyeSamples; });
  return found == qualities.end() ? -1 : int(found - qualities.begin());
}
void Preferences::quality(int place) {
  const auto& chosen = qualities[size_t(std::clamp(place, 0, int(qualities.size()) - 1))];
  detail = chosen.detail;
  samples = chosen.samples;
  eyeSamples = chosen.eyeSamples;
}

bool Preferences::bind(int binding, int key) {
  if (binding < 0 || binding >= int(std::size(table)) || !bindable(key, table[binding].scope))
    return false;
  auto next = keys;
  for (size_t i = 0; i < std::size(table); ++i)
    if (keys[i] == key && (table[i].scope & table[binding].scope))
      next[i] = keys[size_t(binding)];
  next[size_t(binding)] = key;
  // The other key may not suit every action that it was handed to.
  if (!consistent(next))
    return false;
  keys = next;
  return true;
}

int Preferences::meaning(int key, Scope scope) const {
  bool moved = false;
  for (size_t i = 0; i < std::size(table); ++i) {
    if (!(table[i].scope & scope))
      continue;
    if (keys[i] == key)
      return table[i].usual;
    moved |= table[i].usual == key;
  }
  return moved ? 0 : key;
}

std::string Preferences::spell(std::string_view text, Scope scope) const {
  std::string result;
  while (!text.empty()) {
    const auto from = text.find('['), to = text.find(']', from == text.npos ? 0 : from);
    if (from == text.npos || to == text.npos)
      break;
    result += text.substr(0, from);
    const auto usual = text.substr(from + 1, to - from - 1);
    int key = keyNamed(usual);
    for (size_t i = 0; i < std::size(table); ++i)
      if (key && table[i].usual == key && (table[i].scope & scope)) {
        key = keys[i];
        break;
      }
    result += key ? keyName(key) : text.substr(from, to - from + 1);
    text.remove_prefix(to + 1);
  }
  return result += text;
}

QualityTrial::QualityTrial(Preferences& p) : chosen(p), now{{}, p.detail, p.samples, p.eyeSamples} {}

bool QualityTrial::judge(float milliseconds) {
  constexpr int settle = 12;  // frames until the time belongs to the new quality
  constexpr int lowest = 50;
  // The player was faster.
  if (chosen.detail != now.detail || chosen.samples != now.samples || chosen.eyeSamples != now.eyeSamples)
    return true;
  if (++frame <= settle)
    return false;
  times[size_t(frame - settle - 1)] = milliseconds;
  if (frame - settle < int(times.size()))
    return false;
  frame = 0;
  std::ranges::nth_element(times, times.begin() + times.size() / 2);
  const int place = chosen.quality();
  // The view on foot takes more samples in better qualities, so they need more to spare.
  const float limit = place > 1 ? 7.f : place == 1 ? 9.f : 12.f;
  if (times[times.size() / 2] <= limit || place < 0)
    return true;
  ++steps;
  if (place)
    chosen.quality(place - 1);
  else
    chosen.detail = lowest;
  now = {{}, chosen.detail, chosen.samples, chosen.eyeSamples};
  return !place;
}
}  // namespace battle
