#include "council.hpp"
#include "platform/system.hpp"
#include <utility>

namespace battle::rts {
using namespace ink;
using std::format;

namespace {
struct Entry {
  std::string_view name;
  Mark symbol;
};
constexpr Entry chapters[]{{"Display", Mark::Screen}, {"Graphics", Mark::Eye},  {"Interface", Mark::Info}, {"Controls", Mark::Mouse},
                           {"Keys", Mark::Keyboard},  {"Game", Mark::Flag},     {"About", Mark::Castle}};
constexpr Window::Extent sizes[]{{1280, 720},  {1366, 768},  {1600, 900},  {1920, 1080},
                                 {2560, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}};
constexpr int pauses[]{0, 2, 5, 10, 15, 30};
constexpr std::string_view topicNames[]{"View", "Town", "Orders", "First person"};

// The neighbours of a value in an ascending list, or -1 at its ends.
template <typename List>
std::pair<int, int> around(const List& list, int value) {
  int less = -1, more = -1;
  for (int i = 0; i < int(std::size(list)); ++i) {
    if (list[i] < value)
      less = i;
    if (list[i] > value && more < 0)
      more = i;
  }
  return {less, more};
}
}  // namespace

// Arrow keys walk through the page and change it, just as the pointer does.
void Council::preferenceKey(int key) {
  if (chooser.waiting >= 0) {
    takeKey(key);
    return;
  }
  const int rows = int(chooser.steps.size()), last = int(Chapter::Count) - 1;
  const auto turn = [&](int by) {
    chooser.chapter = Chapter(std::clamp(int(chooser.chapter) + by, 0, last));
    chooser.row = -1;
    chooser.note.clear();
  };
  switch (key) {
    case Key::Escape: closeOverlay(); break;
    case Key::PageUp: turn(-1); break;
    case Key::PageDown: turn(1); break;
    case Key::Tab: turn(chooser.chapter == Chapter(last) ? -last : 1); break;
    case Key::Down: chooser.row = rows ? std::min(chooser.row + 1, rows - 1) : -1; break;
    case Key::Up: chooser.row = std::max(chooser.row - 1, rows ? 0 : -1); break;
    case Key::Left: case Key::Right: case Key::Enter: case Key::Space:
      if (chooser.row >= 0 && chooser.row < rows) {
        const auto change = key == Key::Left ? chooser.steps[size_t(chooser.row)].first : chooser.steps[size_t(chooser.row)].second;
        if (change)
          change();
      }
      break;
    default: break;
  }
}

void Council::takeKey(int key) {
  const int action = std::exchange(chooser.waiting, -1);
  chooser.note.clear();
  if (key == Key::Escape)
    return;
  const auto all = bindings();
  const auto before = prefs;
  if (!prefs.bind(action, key)) {
    chooser.note = keyName(key).empty() ? "This key cannot be used here."
                                        : format("{} is reserved. Please choose another key.", keyName(key));
    return;
  }
  chooser.note = format("{} now uses {}.", all[size_t(action)].label, keyName(key));
  for (int i = 0; i < int(all.size()); ++i)
    if (i != action && prefs.key(i) != before.key(i))
      chooser.note += format(" {} moved to {}.", all[size_t(i)].label, keyName(prefs.key(i)));
}

// One line of the page, with room for a control at its right end.
Box Council::option(std::string_view name, std::string_view about, Action less, Action more) {
  const int place = int(chooser.steps.size());
  const Box row{chooser.area.x, chooser.y, chooser.area.w, 63};
  const bool current = chooser.row == place;
  if (current || row.has(mouse))
    g.rect(row, blue, current ? .62f : .3f);
  if (current)
    g.rect({row.x, row.y, 3, row.h}, gold);
  if (place)
    g.rect({row.x, row.y, row.w, 1}, line, .32f);
  g.text(row.x + 18, row.y + 22, name, cream, Font::Button);
  g.text(row.x + 18, row.y + 45, fit(spelt(about), row.w - 340, Font::Tiny), muted, Font::Tiny);
  chooser.steps.push_back({std::move(less), std::move(more)});
  chooser.y += row.h;
  return {row.x + row.w - 298, row.y + 13, 280, 37};
}

void Council::choice(Box b, std::string_view value, Action less, Action more) {
  const Box first{b.x, b.y, 36, b.h}, last{b.x + b.w - 36, b.y, 36, b.h}, middle{b.x + 40, b.y, b.w - 80, b.h};
  g.rect(middle, 0x0d181b, .95f);
  g.border(middle, line, .6f);
  g.text(middle.centre().x, middle.centre().z, fit(std::string(value), middle.w - 14), cream, Font::Bold, Aln::Middle);
  const bool lower = bool(less), higher = bool(more);
  button(first, "", std::move(less), false, "", lower);
  button(last, "", std::move(more), false, "", higher);
  g.mark(Mark::Left, first.centre(), 13, lower ? cream : dim, lower ? 1.f : .45f);
  g.mark(Mark::Right, last.centre(), 13, higher ? cream : dim, higher ? 1.f : .45f);
}

void Council::toggle(Box b, bool on, Action flip) {
  const Box track{b.x + b.w - 64, b.centre().z - 14, 64, 28};
  g.rect(track, on ? 0xbf823f : 0x142226, .99f);
  g.border(track, on || track.has(mouse) ? gold : 0x675e4e, .9f);
  const Box knob{on ? track.x + 33 : track.x + 4, track.y + 4, 27, 20};
  g.rect(knob, on ? cream : muted);
  g.fade(knob, on ? 0xd8b877 : 0x74827f, .6f, true, true);
  g.text(track.x - 16, b.centre().z, on ? "On" : "Off", on ? gold : muted, Font::Bold, Aln::Right);
  hit({track.x - 60, b.y, track.w + 60, b.h}, std::move(flip));
}

void Council::slider(Box b, int value, int low, int high, int by, std::string_view text, std::function<void(int)> set) {
  const Box track{b.x + 10, b.centre().z - 3, b.w - 92, 6}, zone{track.x - 10, b.y, track.w + 20, b.h};
  const float at = track.w * float(std::clamp(value, low, high) - low) / float(high - low);
  g.rect(track, 0x0a1316);
  g.border(track, line, .75f);
  g.rect({track.x, track.y, at, track.h}, gold, .9f);
  const Point knob{track.x + at, b.centre().z};
  g.disc(knob, 11, dark, 1, false);
  g.disc(knob, 9, zone.has(mouse) || dragging ? cream : gold, 1, false);
  g.disc(knob, 3.4f, dark, .8f, false);
  g.text(b.x + b.w, b.centre().z, text, cream, Font::Bold, Aln::Right);
  hit(zone, [this, track, low, high, by, set = std::move(set)] {
    dragging = [=](Point p) {
      const float share = std::clamp((p.x - track.x) / track.w, 0.f, 1.f);
      set(std::clamp(low + int(std::round(share * float(high - low) / float(by))) * by, low, high));
    };
    dragging(mouse);
  });
}

void Council::displayOptions() {
  const auto flip = [](bool& value) { return [&value] { value = !value; }; };
  toggle(option("Fullscreen", "Alt + Enter or F11 also switches.", flip(prefs.fullscreen), flip(prefs.fullscreen)), prefs.fullscreen,
         flip(prefs.fullscreen));

  // Only what fits this screen, and whatever the player dragged out by hand.
  const auto now = window ? window->restored() : Window::Extent{screen.w, screen.h};
  const auto most = window ? window->display() : now;
  const auto pixels = [](Window::Extent e) { return e.w * 10000 + e.h; };
  Window::Extent less{}, more{};
  for (const auto size : sizes) {
    if (pixels(size) < pixels(now))
      less = size;
    if (pixels(size) > pixels(now) && !more.w && size.w <= most.w && size.h <= most.h)
      more = size;
  }
  const auto resize = [this](Window::Extent to) {
    return to.w && window ? Action([this, to] {
      prefs.fullscreen = false;
      window->resize(to.w, to.h);
    }) : Action{};
  };
  const bool covers = prefs.fullscreen;
  const auto smaller = covers ? Action{} : resize(less), larger = covers ? Action{} : resize(more);
  choice(option("Window size", covers ? "The picture fills the whole screen now." : "You can also drag the border of the window.", smaller, larger),
         covers ? format("{} x {}", most.w, most.h) : format("{} x {}", now.w, now.h), smaller, larger);

  toggle(option("Vertical sync", "Follows the display and prevents torn pictures.", flip(prefs.vsync), flip(prefs.vsync)), prefs.vsync,
         flip(prefs.vsync));
  const auto [slower, faster] = around(frameLimits, prefs.frameLimit ? prefs.frameLimit : 100000);
  const auto limit = [this](int place) {
    return place < 0 ? Action{} : Action([this, place] { prefs.frameLimit = frameLimits[size_t(place)]; });
  };
  // The list begins with "none", which is above every limit.
  const auto fewer = limit(slower > 0 ? slower : -1), extra = limit(prefs.frameLimit ? std::max(faster, 0) : -1);
  choice(option("Frame limit", "Saves power and keeps the computer quiet.", fewer, extra),
         prefs.frameLimit ? format("{} per second", prefs.frameLimit) : "No limit", fewer, extra);
}

void Council::graphicsOptions() {
  const int level = prefs.quality(), top = int(qualities.size()) - 1;
  const auto pick = [this](int place) { return Action([this, place] { prefs.quality(place); }); };
  const auto lower = level == 0 ? Action{} : pick(level < 0 ? 1 : level - 1), higher = level == top ? Action{} : pick(level < 0 ? 2 : level + 1);
  choice(option("Quality", "Sets the three options below together.", lower, higher), level < 0 ? "Custom" : qualities[size_t(level)].name, lower,
         higher);

  const auto detail = [this](int value) { prefs.detail = std::clamp(value, 50, 100); };
  slider(option("Render resolution", "Lower is faster. Text and icons stay sharp.", [=, this] { detail(prefs.detail - 5); },
                [=, this] { detail(prefs.detail + 5); }),
         prefs.detail, 50, 100, 5, format("{}%", prefs.detail), detail);

  const auto rays = [&](std::string_view name, std::string_view about, int& value) {
    const auto change = [&value](int by) { return Action([&value, by] { value = std::clamp(value + by, 1, 8); }); };
    const auto fewer = value > 1 ? change(-1) : Action{}, extra = value < 8 ? change(1) : Action{};
    choice(option(name, about, fewer, extra), format("{} per pixel", value), fewer, extra);
  };
  rays("Light samples, town view", "More give calmer shadows and cost speed.", prefs.samples);
  rays("Light samples, first person", "Grass and faces up close need the most.", prefs.eyeSamples);

  // An unknown name, perhaps of a card that is gone, counts as automatic.
  const auto& cards = machine.cards;
  const auto found = std::ranges::find(cards, prefs.card);
  const int chosen = found == cards.end() ? -1 : int(found - cards.begin()), count = int(cards.size());
  const auto card = [this](int place) { return Action([this, place] { prefs.card = place < 0 ? "" : machine.cards[size_t(place)]; }); };
  const auto before = chosen >= 0 ? card(chosen - 1) : Action{}, after = chosen + 1 < count ? card(chosen + 1) : Action{};
  const auto wanted = chosen < 0 ? std::string("Strongest") : prefs.card;
  const bool waits = chosen >= 0 && prefs.card != machine.card;
  choice(option("Graphics card", waits ? "Used from the next start of the game." : format("In use: {}", machine.card), before, after), wanted,
         before, after);
}

void Council::interfaceOptions() {
  const auto flip = [](bool& value) { return [&value] { value = !value; }; };
  // The language of the system comes first, then English and every catalogue.
  const auto languages = i18n::available();
  const int count = int(languages.size());
  int chosen = -1;
  for (int i = 0; i < count; ++i)
    if (languages[size_t(i)].code == prefs.language)
      chosen = i;
  const auto language = [this, languages, count](int place) {
    if (place < -1 || place >= count)
      return Action{};
    return Action([this, code = place < 0 ? std::string() : languages[size_t(place)].code] { prefs.language = code; });
  };
  const auto former = language(chosen < 0 ? -2 : chosen - 1), next = language(chosen + 1);
  choice(option("Language", "Each player of a match can use another one.", former, next),
         chosen < 0 ? std::string_view("As on this computer") : std::string_view(languages[size_t(chosen)].name), former, next);
  const auto size = [this](int by) { return Action([this, by] { prefs.scale = std::clamp(prefs.scale + by, 60, 100); }); };
  const auto smaller = prefs.scale > 60 ? size(-10) : Action{}, larger = prefs.scale < 100 ? size(10) : Action{};
  choice(option("Interface size", "Smaller leaves more of the town in view.", smaller, larger), format("{}%", prefs.scale), smaller, larger);
  toggle(option("Hints", "Explain what the pointer rests on.", flip(prefs.hints), flip(prefs.hints)), prefs.hints, flip(prefs.hints));
  toggle(option("Reduced motion", "Cuts between views. The first-person view stays level.", flip(prefs.calm), flip(prefs.calm)), prefs.calm,
         flip(prefs.calm));
  toggle(option("Distinct side colours", "Blue, orange, yellow and pink, for colour-blind players.", flip(prefs.distinct),
                flip(prefs.distinct)),
         prefs.distinct, flip(prefs.distinct));
}

void Council::controlOptions() {
  const auto percent = [&](std::string_view name, std::string_view about, int& value, int low, int high) {
    const auto set = [&value, low, high](int to) { value = std::clamp(to, low, high); };
    slider(option(name, about, [&value, set] { set(value - 5); }, [&value, set] { set(value + 5); }), value, low, high, 5,
           format("{}%", value), set);
  };
  const auto invert = [this] { prefs.invert = !prefs.invert; };
  percent("Look speed", "Of the mouse in first person.", prefs.look, 20, 300);
  toggle(option("Invert vertical look", "Push the mouse forward to look down.", invert, invert), prefs.invert, invert);
  // Players know this angle from side to side. The engine wants it from top to bottom.
  const float across = 2 * std::atan(std::tan(prefs.fieldOfView * pi / 360) * float(screen.w) / float(screen.h)) * 180 / pi;
  const auto widen = [this](int to) { prefs.fieldOfView = std::clamp(to, 50, 85); };
  slider(option("Field of view", "Wider shows more to the sides in first person.", [=, this] { widen(prefs.fieldOfView - 1); },
                [=, this] { widen(prefs.fieldOfView + 1); }),
         prefs.fieldOfView, 50, 85, 1, format("{:.0f}\xc2\xb0", across), widen);
  percent("Camera speed", "Of the arrow keys and [W] [A] [S] [D] above the town.", prefs.pan, 30, 300);
  using enum Preferences::Edges;
  const auto edges = [this](int to) { return Action([this, to] { prefs.edges = Preferences::Edges(to); }); };
  const int now = int(prefs.edges);
  const auto less = now > 0 ? edges(now - 1) : Action{}, more = now < 2 ? edges(now + 1) : Action{};
  choice(option("Scroll at screen edges", "Moves the camera while the pointer touches an edge.", less, more),
         prefs.edges == Off ? "Off" : prefs.edges == Always ? "Always" : "In fullscreen", less, more);
}

void Council::keyOptions() {
  const Box area = chooser.area;
  const float tab = (area.w - 24) / 4;
  for (int i = 0; i < int(std::size(topicNames)); ++i)
    button({area.x + float(i) * (tab + 8), area.y, tab, 36}, topicNames[i],
           [this, i] {
             chooser.topic = Topic(i);
             chooser.waiting = -1;
             chooser.note.clear();
           },
           chooser.topic == Topic(i));
  const auto all = bindings();
  const float half = area.w * .5f - 7;
  int place = 0;
  for (int i = 0; i < int(all.size()); ++i) {
    if (all[size_t(i)].topic != chooser.topic)
      continue;
    const Box cell{area.x + float(place % 2) * (half + 14), area.y + 50 + float(place / 2) * 43, half, 39};
    ++place;
    const bool waiting = chooser.waiting == i;
    g.rect(cell, blue, cell.has(mouse) || waiting ? .55f : .26f);
    g.text(cell.x + 14, cell.centre().z, all[size_t(i)].label, cream);
    const bool moved = prefs.key(i) != all[size_t(i)].usual;
    const std::string cap(waiting ? "Press a key" : keyName(prefs.key(i)));
    plate({cell.x + cell.w - 124, cell.y + 4, 120, 31}, waiting ? spelt(cap) : cap, cap,
          [this, i, waiting] {
            chooser.waiting = waiting ? -1 : i;
            chooser.note.clear();
          },
          waiting, moved ? format("Usually {}", keyName(all[size_t(i)].usual)) : "", true, {});
  }
  const std::string_view note = chooser.waiting >= 0     ? "Press the new key. Esc keeps the old one."
                                : !chooser.note.empty() ? std::string_view(chooser.note)
                                                        : "Click a key to change it. Esc, Enter, Ctrl, Alt, the arrows and F1 to F12 stay as they are.";
  g.text(area.x + 2, area.y + 412, fit(std::string(note), area.w, Font::Body), chooser.note.empty() && chooser.waiting < 0 ? muted : gold);
}

void Council::gameOptions() {
  const auto [less, more] = around(pauses, prefs.autosave);
  const auto wait = [this](int place) {
    return place < 0 ? Action{} : Action([this, place] { prefs.autosave = pauses[place]; });
  };
  const auto shorter = wait(less), longer = wait(more);
  choice(option("Autosave", "Keeps the last three. Only the host saves a shared match.", shorter, longer),
         prefs.autosave ? format("Every {} minutes", prefs.autosave) : "Off", shorter, longer);
  const auto flip = [this] { prefs.pauseAway = !prefs.pauseAway; };
  toggle(option("Pause in the background", "A local match waits while you use another program.", flip, flip), prefs.pauseAway, flip);
  if (!machine.folder.empty()) {
    const auto show = [this] {
      std::error_code error;
      std::filesystem::create_directories(machine.folder, error);
      if (!platform::reveal(machine.folder))
        chooser.note = "The folder could not be opened.";
    };
    const Box place = option("Your files", chooser.note.empty() ? "Settings, saved towns and the log of the last start." : chooser.note, {}, show);
    button({place.x + 90, place.y, place.w - 90, place.h}, "Open folder", show);
  }
}

void Council::about() {
  const Box area = chooser.area;
  g.crest({area.x + 54, area.y + 52}, 92);
  g.text(area.x + 120, area.y + 36, "Hearth & Levy", cream, Font::Large);
  g.text(area.x + 122, area.y + 78, "Version " GAME_VERSION, gold, Font::Button);
  float y = area.y + 146;
  const auto row = [&](std::string_view what, const std::string& value) {
    g.rect({area.x, y - 21, area.w, 1}, line, .32f);
    g.text(area.x + 18, y, what, muted);
    g.text(area.x + area.w - 18, y, fit(value, area.w - 220), cream, Font::Bold, Aln::Right);
    y += 42;
  };
  row("Graphics card", machine.card);
  row("System", machine.system);
  row("Multiplayer", format("Everyone needs version " GAME_VERSION ", network {}", wire::protocol & 255));
  row("Game", "MIT License. Copyright 2026 SamG-Coder");
  row("Lettering", "Source Sans Pro and Noto, SIL Open Font License");
  row("Privacy", "Nothing leaves this computer except to players you join or host");
  g.text(area.x + 18, y + 8, "The licences are in the folder of the game.", muted, Font::Tiny);
}

void Council::usual(Chapter chapter) {
  const Preferences fresh;
  switch (chapter) {
    case Chapter::Display:
      prefs.fullscreen = fresh.fullscreen;
      prefs.vsync = fresh.vsync;
      prefs.frameLimit = fresh.frameLimit;
      break;
    case Chapter::Graphics:
      prefs.detail = fresh.detail;
      prefs.samples = fresh.samples;
      prefs.eyeSamples = fresh.eyeSamples;
      prefs.card = fresh.card;
      break;
    case Chapter::Interface:  // without the language, or the next page could be unreadable
      prefs.scale = fresh.scale;
      prefs.hints = fresh.hints;
      prefs.calm = fresh.calm;
      prefs.distinct = fresh.distinct;
      break;
    case Chapter::Controls:
      prefs.look = fresh.look;
      prefs.invert = fresh.invert;
      prefs.fieldOfView = fresh.fieldOfView;
      prefs.pan = fresh.pan;
      prefs.edges = fresh.edges;
      break;
    case Chapter::Keys:
      prefs.usualKeys();
      chooser.note = "Every key is back in its usual place.";
      break;
    case Chapter::Game:
      prefs.autosave = fresh.autosave;
      prefs.pauseAway = fresh.pauseAway;
      break;
    default: break;
  }
}

void Council::preferencePage() {
  static_assert(std::size(chapters) == size_t(Chapter::Count));
  constexpr float wide = 1040, high = 672, menu = 228;
  const Box frame = sheet(wide, high, Mark::Cog, "Settings");
  for (int i = 0; i < int(Chapter::Count); ++i) {
    const Box tab{frame.x + 24, frame.y + 102 + float(i) * 50, menu - 24, 44};
    const bool active = chooser.chapter == Chapter(i), over = tab.has(mouse);
    if (active || over)
      g.rect(tab, active ? gold : blue, active ? .98f : .7f);
    if (active)
      g.fade(tab, 0xb18142, .32f, true);
    g.mark(chapters[i].symbol, {tab.x + 24, tab.centre().z}, 21, active ? dark : brass);
    g.text(tab.x + 48, tab.centre().z, chapters[i].name, active ? dark : cream, Font::Button);
    hit(tab, [this, i] {
      chooser.chapter = Chapter(i);
      chooser.row = -1;
      chooser.waiting = -1;
      chooser.note.clear();
    });
    hits.back().label = chapters[i].name;
  }
  g.rect({frame.x + menu + 14, frame.y + 102, 1, high - 180}, line, .4f);

  chooser.area = {frame.x + menu + 30, frame.y + 102, wide - menu - 54, high - 180};
  chooser.y = chooser.area.y;
  chooser.steps.clear();
  switch (chooser.chapter) {
    case Chapter::Display: displayOptions(); break;
    case Chapter::Graphics: graphicsOptions(); break;
    case Chapter::Interface: interfaceOptions(); break;
    case Chapter::Controls: controlOptions(); break;
    case Chapter::Keys: keyOptions(); break;
    case Chapter::Game: gameOptions(); break;
    default: about(); break;
  }
  const float low = frame.y + high - 58;
  g.rect({frame.x + 24, low - 16, wide - 48, 1}, line, .6f);
  if (chooser.chapter != Chapter::About)
    button({chooser.area.x, low, 210, 38}, "Restore defaults", [this] { usual(chooser.chapter); }, false,
           format("Bring back the usual choices for {}", chapters[size_t(chooser.chapter)].name));
  g.text(frame.x + 24, low + 19, "Changes apply at once.", dim, Font::Tiny);
  button({frame.x + wide - 194, low, 170, 38}, "Done", [this] { closeOverlay(); }, true);
}
}  // namespace battle::rts
