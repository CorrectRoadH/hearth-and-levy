#include "council.hpp"
#include <random>
#include <utility>

namespace battle::rts {
using namespace ink;
using std::format;

// Pages that lie over the lobby or a match. While one is open, everything
// behind it stays in view and out of reach.
void Council::openOverlay(Overlay next) {
  drawer = -1;
  focus = Field::None;
  keys.fill(false);
  drag = mapDrag = pan = false;
  dragging = {};
  shelf = {};
  if (next == Overlay::Towns)
    towns.refresh();
  overlay = next;
  // Nobody else waits for a local match.
  if (next == Overlay::Preferences) {
    const auto last = chooser.chapter;
    chooser = {};
    chooser.chapter = last;
  }
  if ((next == Overlay::Preferences || next == Overlay::Guide) && playing() && session.mode == Mode::Local && !session.paused && !world().finished()) {
    session.pause(true);
    resumeAfter = true;
  }
}

void Council::closeOverlay() {
  overlay = Overlay::None;
  dragging = {};
  chooser.waiting = -1;
  if (std::exchange(resumeAfter, false) && playing() && session.paused)
    session.pause(false);
}

bool Council::overlayKey(int key) {
  switch (overlay) {
    case Overlay::None: return false;
    case Overlay::Preferences: preferenceKey(key); return true;
    case Overlay::Towns:
      if (key == Key::Escape) {
        if (shelf.doomed.empty())
          closeOverlay();
        shelf.doomed.clear();
      }
      if (key == Key::Down || key == Key::Up)
        scrollTowns(key == Key::Down ? 1 : -1);
      return true;
    case Overlay::Guide:
      if (key == Key::Down || key == Key::PageDown || key == Key::Up || key == Key::PageUp)
        guideTopic += key == Key::Down || key == Key::PageDown ? 1 : -1;
      [[fallthrough]];
    case Overlay::Result:
      if (key == Key::Escape)
        closeOverlay();
      return true;
  }
  return true;
}

void Council::drawOverlay() {
  switch (overlay) {
    case Overlay::None: return;
    case Overlay::Preferences: preferencePage(); break;
    case Overlay::Towns: townsPage(); break;
    case Overlay::Result: resultPage(); break;
    case Overlay::Guide: guidePage(); break;
  }
  tip();
}

Box Council::sheet(float wide, float high, Mark mark, std::string_view title) {
  i18n::place(title);
  const Box area{(g.width - wide) * .5f, (g.height - high) * .5f, wide, high}, all{0, 0, g.width, g.height};
  g.rect(all, 0x04090c, .6f);
  surfaces.push_back(all);
  hit(all, {});
  g.panel(area);
  g.mark(mark, {area.x + 44, area.y + 44}, 30, gold);
  g.text(area.x + 70, area.y + 44, title, cream, Font::Large);
  const Box shut{area.x + wide - 58, area.y + 27, 34, 34};
  button(shut, "", [this] { closeOverlay(); }, false, "Close   Esc");
  g.mark(Mark::Cross, shut.centre(), 15, cream);
  g.rect({area.x + 24, area.y + 82, wide - 48, 1}, line, .6f);
  return area;
}

void Council::scrollTowns(int by) {
  shelf.first = std::clamp(shelf.first + by, 0, std::max(0, int(towns.list().size()) - Shelf::rows));
  shelf.doomed.clear();
}

void Council::openTown(const SavedTown& town) {
  if (!town.hosted) {
    if (session.restoreTown(town.file))
      closeOverlay();
    return;
  }
  // Everyone finds the seat of the saved match under the same name.
  if (session.mode == Mode::Local && !session.host())
    return;
  addresses = session.joinAddresses();
  session.await(town.settings, town.gone);
  resuming = town;
  rematch = false;
  nickname = town.settings.slots[0].name;
  closeOverlay();
}

// Begins what the lobby shows: a new match, or a saved one whose players
// are back. The council of a town stands in for whoever is still missing.
void Council::startMatch() {
  rematch = false;
  if (session.awaiting() && resuming) {
    session.restoreTown(resuming->file, true);
    return;
  }
  if (session.mode == Mode::Local) {
    if (nickname.empty())
      nickname = "Player";
    session.settings.slots[0].name = nickname;
    configureLocalRivals(session.settings, localRivals, rivalLevel());
  }
  if (newLand)
    session.settings.seed = std::random_device{}();
  session.startFromLobby();
}

void Council::keepTown() {
  if (!playing() || !session.authority() || world().finished() || !prefs.autosave || !towns.ready())
    return;
  session.settle();
  saveTown(true);
}

void Council::townsPage() {
  const Box area = sheet(900, 680, Mark::Save, "Saved towns");
  const auto& list = towns.list();
  const float left = area.x + 24, wide = area.w - 48;
  if (list.empty()) {
    g.mark(Mark::Castle, {area.centre().x, area.y + 270}, 70, gold, .7f);
    g.text(area.centre().x, area.y + 342, "No saved towns yet", cream, Font::Heading, Aln::Middle);
    g.text(area.centre().x, area.y + 374,
           prefs.autosave ? format("Save one from the menu of a match. The game also saves every {} minutes.", prefs.autosave)
                          : "Save one from the menu of a match.",
           muted, Font::Body, Aln::Middle);
  }
  shelf.first = std::clamp(shelf.first, 0, std::max(0, int(list.size()) - Shelf::rows));
  for (int i = 0; i < std::min(Shelf::rows, int(list.size()) - shelf.first); ++i) {
    const auto& town = list[size_t(shelf.first + i)];
    const Box row{left, area.y + 96 + float(i) * 71, wide, 66};
    const bool doomed = shelf.doomed == town.file;
    g.rect(row, blue, row.has(mouse) || doomed ? .56f : .28f);
    g.mark(town.hosted ? Mark::Flag : town.settings.slots[0].hero ? Mark::Person : Mark::Castle, {row.x + 34, row.centre().z}, 28, gold);
    g.text(row.x + 66, row.y + 23, town.title(), cream, Font::Button);
    g.text(row.x + 66, row.y + 47, town.about(), muted, Font::Label);
    g.text(row.x + wide - 262, row.y + 23, town.when(), cream, Font::Body, Aln::Right);
    g.text(row.x + wide - 262, row.y + 47, town.automatic ? "Saved by the game" : "Saved by you", muted, Font::Label, Aln::Right);
    const Box first{row.x + wide - 246, row.y + 14, 116, 38}, second{row.x + wide - 122, row.y + 14, 108, 38};
    if (doomed) {
      button(first, "Delete it", [this, file = town.file] {
        shelf.doomed.clear();
        if (!towns.remove(file))
          session.message("This file could not be deleted.");
      }, true, "There is no way back.");
      button(second, "Keep it", [this] { shelf.doomed.clear(); });
    } else {
      button(first, town.hosted ? "Host again" : "Continue", [this, town] { openTown(town); }, i == 0 && !shelf.first,
             town.hosted ? "Opens a lobby. Players return to their seats under the same names." : "Continue with the rules of this match.",
             session.authority() && (town.hosted || session.mode == Mode::Local));
      button(second, "Delete", [this, file = town.file] { shelf.doomed = file; }, false, "Remove this file");
    }
  }
  const float low = area.y + area.h - 58;
  g.rect({left, low - 16, wide, 1}, line, .6f);
  if (const int rest = int(list.size()) - Shelf::rows; rest > 0) {
    const Box newer{left, low, 40, 38}, older{left + 46, low, 40, 38};
    button(newer, "", [this] { scrollTowns(-1); }, false, "Newer", shelf.first > 0);
    button(older, "", [this] { scrollTowns(1); }, false, "Older", shelf.first < rest);
    g.mark(Mark::Up, newer.centre(), 13, shelf.first > 0 ? cream : dim);
    g.mark(Mark::Down, older.centre(), 13, shelf.first < rest ? cream : dim);
    g.text(left + 104, low + 19, format("{} to {} of {}", shelf.first + 1, std::min(shelf.first + Shelf::rows, int(list.size())), list.size()),
           muted);
  }
  button({area.x + area.w - 194, low, 170, 38}, "Close", [this] { closeOverlay(); });
}

bool Council::saveTown(bool automatic) {
  if (!towns.ready() || !session.authority()) {
    if (!automatic)
      session.message("No folder for saved towns is available.");
    return false;
  }
  const auto shown = std::pair{session.status, session.notice};
  const bool done = session.save(automatic ? towns.automatic() : towns.fresh());
  // The game keeps its own habit to itself.
  if (automatic)
    std::tie(session.status, session.notice) = shown;
  if (done) {
    sinceSave = 0;
    towns.refresh();
  }
  return done;
}

void Council::tend(float seconds) {
  gather();
  if (!playing()) {
    const auto& seats = session.settings.slots;
    if (!session.awaiting())
      resuming.reset();
    // Whoever asked for a rematch is ready, and the last one starts it.
    if (rematch && session.mode == Mode::Guest && !session.world) {
      rematch = false;
      auto me = seats[session.local];
      me.ready = true;
      session.ready(me);
    } else if (rematch && session.mode == Mode::Host && !session.world && !session.restoring()) {
      const bool everyone = std::ranges::all_of(seats, [](const Slot& s) { return s.seat != Seat::Human || s.ready; });
      if (!session.settings.valid())
        rematch = false;
      else if (everyone)
        startMatch();
    }
    return;
  }
  if (world().finished()) {
    if (!std::exchange(resultShown, true) && hud) {
      viewControl.reset();
      openOverlay(Overlay::Result);
    }
    return;
  }
  if (session.paused || !session.authority() || !prefs.autosave || !towns.ready())
    return;
  sinceSave += seconds;
  // An order may be on its way. Try again shortly.
  if (sinceSave > float(prefs.autosave) * 60 && !saveTown(true))
    sinceSave -= 2;
}

// What the match came to, and the ways on from here.
void Council::resultPage() {
  const auto& w = world();
  const auto& t = town();
  const auto& mine = side();
  const auto& seats = w.config.slots;
  const bool draw = w.winner == players;
  const bool won = w.winner == (t.hero.outlaw ? bandVictory(session.local) : seats[session.local].team);
  const Box area = sheet(760, 652, won ? Mark::Laurel : Mark::Flag, draw ? "Draw" : won ? "Victory" : "Defeat");
  const float left = area.x + 32, wide = area.w - 64;
  const int day = 1 + w.tick / Community::day;
  const auto span = day == 1 ? std::string("a single day") : format("{} days", day);
  g.text(left, area.y + 112,
         draw  ? format("No town stands after {}.", span)
         : won ? t.hero.outlaw ? format("Your band rules the land after {}.", span) : format("Your side holds the land after {}.", span)
               : mine.defeated >= 0 ? format("Your town fell on day {}.", 1 + mine.defeated / Community::day)
                                    : format("The land has another ruler after {}.", span),
         won ? gold : cream, Font::Heading);

  const std::pair<std::string_view, int> deeds[]{{"Buildings raised", mine.raised}, {"Soldiers trained", t.enlisted},
                                                 {"Enemies defeated", mine.slain},  {"Children born", t.births},
                                                 {"Food gathered", mine.collected[0]}, {"Timber cut", mine.collected[1]},
                                                 {"Stone cut", mine.collected[2]},  {"Coins earned", mine.earned}};
  g.label(left, area.y + 156, "YOUR TOWN");
  for (int i = 0; i < int(std::size(deeds)); ++i) {
    const Box cell{left + float(i % 4) * (wide + 10) / 4, area.y + 172 + float(i / 4) * 76, (wide + 10) / 4 - 10, 68};
    g.rect(cell, blue, .32f);
    g.text(cell.centre().x, cell.y + 26, std::to_string(deeds[i].second), gold, Font::Heading, Aln::Middle);
    g.text(cell.centre().x, cell.y + 51, deeds[i].first, muted, Font::Label, Aln::Middle);
  }
  g.label(left, area.y + 352, "THE TOWNS");
  float y = area.y + 382;
  for (int i = 0; i < players; ++i) {
    const auto& seat = seats[i];
    if (!seat.active() && session.settings.slots[i].name.empty())
      continue;
    g.rect({left, y - 17, wide, 34}, blue, i == session.local ? .5f : .22f);
    g.disc({left + 18, y}, 6, sideColour(i), 1, false);
    g.text(left + 38, y, seat.name.empty() ? format("{} rival", name(seat.seat)) : seat.name, i == session.local ? gold : cream, Font::Bold);
    g.text(left + 260, y, name(seat.faction), muted);
    g.text(left + 430, y, format("Team {}", seat.team + 1), muted);
    const bool holds = !draw && w.winner == seat.team;
    g.text(left + wide - 14, y, holds ? "Prevailed" : "Fell", holds ? green : red, Font::Bold, Aln::Right);
    y += 38;
  }

  const float low = area.y + area.h - 62;
  g.rect({area.x + 24, low - 14, area.w - 48, 1}, line, .6f);
  const bool guest = !session.authority();
  button({area.x + 24, low, 190, 42}, guest ? "Leave match" : "Return to lobby", [this, guest] {
    closeOverlay();
    if (guest)
      session.leave();
    else
      session.lobby();
    page = Page::None;
  });
  button({area.x + 224, low, 170, 42}, "Look around", [this] { closeOverlay(); }, false, "The menu brings this page back.");
  button({area.x + area.w - 254, low, 230, 42},
         guest ? rematch ? "Waiting for the host" : "Ask for a rematch" : session.mode == Mode::Host ? "Rematch" : "Play again",
         [this, guest] {
           if (guest) {
             rematch = !rematch;
             return;
           }
           closeOverlay();
           rematch = session.mode == Mode::Host;
           session.lobby();
           if (!rematch)
             startMatch();
         },
         true,
         guest ? "You are ready as soon as the host returns to the lobby."
         : session.mode == Mode::Host ? "Starts as soon as every player is ready." : "The same terms on new land.");
}
}  // namespace battle::rts
