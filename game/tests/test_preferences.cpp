#include "platform/system.hpp"
#include "play/preferences.hpp"
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>

// Checks that choices survive a file, that a damaged file cannot break the game, and that every way of
// giving keys to actions leaves each action within reach.
using namespace battle;

namespace {
void require(bool holds, const char* what) {
  if (!holds)
    throw std::runtime_error(what);
}
int place(std::string_view id) {
  const auto all = bindings();
  for (size_t i = 0; i < all.size(); ++i)
    if (all[i].id == id)
      return int(i);
  throw std::runtime_error("Unknown action");
}
void save(const std::filesystem::path& file, std::string_view text) {
  std::ofstream out(file, std::ios::binary);
  out << text;
}
void unique(const Preferences& p) {
  const auto all = bindings();
  for (size_t i = 0; i < all.size(); ++i)
    for (size_t j = 0; j < i; ++j)
      require(!(all[i].scope & all[j].scope) || p.key(int(i)) != p.key(int(j)), "Two actions share a key");
}
void files(const std::filesystem::path& folder) {
  const auto file = folder / "deeper" / "settings.ini";
  require(Preferences::read(file) == Preferences{}, "A missing file has to give the usual choices");
  Preferences p;
  p.fullscreen = true;
  p.width = 1920;
  p.height = 1080;
  p.card = "Some Card (TM) = 9000";
  p.quality(3);
  p.edges = Preferences::Edges::Always;
  p.name = "Greta of Wye";
  p.language = "zh-CN";
  p.address = "192.168.1.20:27770";
  p.look = 145;
  require(p.bind(place("camera-up"), Key::Period), "A free key has to be accepted");
  require(p.write(file) && Preferences::read(file) == p, "Choices changed on their way through a file");
  require(p.write(file) && Preferences::read(file) == p, "A second write has to replace the first");
  require(!Preferences{}.write({}), "Nothing can be written without a place");

  save(file, "rays-overhead = 9999\nresolution = -4\nlook-speed = fast\nname = \x01\x02\nfield-of-view=70 \r\n\nnonsense\n= 4\n"
             "unknown = 1\nfullscreen = maybe\nedge-scrolling = 7\nfaction = 3\nkey.orders = Escape\nkey.nothing = B\n");
  p = Preferences::read(file);
  require(p.samples == 8 && p.detail == 50 && p.look == 100 && p.name == "Player" && p.fieldOfView == 70 && !p.fullscreen &&
              p.edges == Preferences::Edges::Always && p.faction == 2 && p.key(place("orders")) == 'B',
          "A damaged file has to leave sensible choices");
  save(file, "key.orders = M\n");
  require(Preferences::read(file).key(place("orders")) == 'B', "A file with two actions on one key has to be refused");
  save(file, "key.orders = M\nkey.militia = B\n");
  p = Preferences::read(file);
  require(p.key(place("orders")) == 'M' && p.key(place("militia")) == 'B', "Exchanged keys have to survive");
  save(file, std::string(100000, 'x'));
  require(Preferences::read(file) == Preferences{}, "A huge file has to be ignored");
}
void keys() {
  Preferences p;
  unique(p);
  for (int key = 0; key < Key::Count; ++key)
    require(p.meaning(key, InTown) == key && p.meaning(key, InPerson) == key, "The usual keys have to mean themselves");
  require(p.bind(place("camera-up"), 'Z') && p.meaning('Z', InTown) == 'W' && !p.meaning('W', InTown) &&
              p.meaning('W', InPerson) == 'W',
          "Only the view from above has to change");
  require(p.bind(place("orders"), 'G') && p.key(place("watch")) == 'B' && p.meaning('B', InTown) == 'G', "Keys have to change places");
  for (int key : {int(Key::Escape), int(Key::Enter), int(Key::Control), int(Key::Up), int(Key::F1), int(Key::F11), int('0'), int('Y'), 0, 999, -5})
    require(!p.bind(place("orders"), key), "A reserved key was given away");
  require(!p.bind(place("work"), '3') && !p.bind(place("follow"), Key::Shift), "A key outside of its view was given away");
  require(!p.bind(-1, 'B') && !p.bind(9999, 'B'), "An unknown action has to be refused");
  unique(p);
  // No order of choices may lose an action.
  unsigned state = 7;
  auto roll = [&](int range) {
    state = state * 1664525u + 1013904223u;
    return int((state >> 9) % unsigned(range));
  };
  for (int i = 0; i < 20000; ++i) {
    p.bind(roll(int(bindings().size())), roll(Key::Count));
    unique(p);
  }
  for (size_t i = 0; i < bindings().size(); ++i)
    for (Scope scope : {InTown, InPerson})
      if (bindings()[i].scope & scope)
        require(p.meaning(p.key(int(i)), scope) == bindings()[i].usual, "An action is out of reach");
  p.usualKeys();
  require(p == [] { Preferences q; return q; }(), "The usual keys did not come back");

  require(p.spell("Orders   [B]", InTown) == "Orders   B" && p.spell("[Shift] + [G]", InTown) == "Shift + G", "Usual names are wrong");
  p.bind(place("orders"), Key::PageUp);
  p.bind(place("interface"), 'O');
  require(p.spell("Orders   [B] and [Tab], [B", InTown) == "Orders   Page up and O, [B", "Chosen names are wrong");
  require(p.spell("[B]   Journal", InPerson) == "B   Journal" && p.spell("[Anything]", InTown) == "[Anything]", "Names leaked between views");
}
void qualityLevels() {
  Preferences p;
  require(qualities[size_t(p.quality())].name == "High", "The usual quality has to be High");
  for (int i = 0; i < int(qualities.size()); ++i) {
    p.quality(i);
    require(p.quality() == i, "A quality does not recognise itself");
  }
  p.samples = 7;
  require(p.quality() == -1, "A mix has no name");
}
// Returns the quality that a card ends up with whose lobby takes this long in the usual one.
Preferences settled(float usual) {
  Preferences p;
  QualityTrial trial(p);
  for (int frame = 0; frame < 200; ++frame) {
    const float share = float(p.detail * p.detail) / 10000.f * (.8f + .1f * float(p.samples));
    // Single frames may take much longer, and the first ones belong to the quality before.
    if (trial.judge(usual * share * (frame % 7 == 3 ? 5.f : 1.f))) {
      require(trial.lowered() == !(p == Preferences{}), "The trial forgot what it did");
      return p;
    }
  }
  throw std::runtime_error("The trial never ended");
}
void firstStart() {
  require(settled(2.5f).quality() == 2 && settled(0).quality() == 2, "A fast card lost quality");
  require(settled(11).quality() == 1, "A usual card has to get the middle quality");
  require(settled(30).quality() == 0, "A slow card has to get the lowest quality");
  const auto least = settled(300);
  require(least.detail == 50 && least.samples == 1 && least.eyeSamples == 1, "The slowest card kept too much");
  Preferences p;
  QualityTrial trial(p);
  require(!trial.judge(100), "One frame decided");
  p.quality(3);
  require(trial.judge(100) && p.quality() == 3 && !trial.lowered(), "The player's own choice has to stand");
}
}  // namespace

int main() try {
  const auto folder = std::filesystem::temp_directory_path() / ("hearth-preferences-" + std::to_string(platform::processId()));
  std::filesystem::create_directories(folder);
  files(folder);
  std::filesystem::remove_all(folder);
  keys();
  qualityLevels();
  firstStart();
  std::puts("Preferences passed");
} catch (const std::exception& error) {
  std::fprintf(stderr, "%s\n", error.what());
  return 1;
}
