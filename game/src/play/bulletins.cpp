#include "council.hpp"

namespace battle::rts {
using namespace ink;
using std::format;

bool Council::hasAllies() const {
  if (!playing())
    return false;
  const auto& seats = session.settings.slots;
  for (int i = 0; i < players; ++i)
    if (i != session.local && seats[i].seat == Seat::Human && session.sameSide(i, session.local))
      return !town().hero.outlaw;
  return false;
}

void Council::talk(bool on) {
  words.clear();
  if (!on) {
    if (focus == Field::Chat)
      focus = Field::None;
    return;
  }
  if (!canTalk())
    return;
  focus = Field::Chat;
  keys.fill(false);
  toAllies = toAllies && hasAllies();
}

// Collects what is new from the match and from the other players.
void Council::gather() {
  const double now = session.now();
  if (playing()) {
    const auto& w = world();
    const size_t fresh = std::min<size_t>(w.told - newsSeen, w.news.size());
    newsSeen = w.told;
    for (size_t i = w.news.size() - fresh; i < w.news.size(); ++i) {
      const auto& event = w.news[i];
      if (event.player >= 0 && event.player != session.viewer())
        continue;
      const bool alarm = event.text.starts_with("Under attack");
      feed.push_back({"", event.text, alarm ? red : cream, now, event.p});
    }
  }
  for (const auto& said : session.chat)
    if (said.time > chatSeen) {
      chatSeen = said.time;
      const auto& name = session.settings.slots[said.slot].name;
      feed.push_back({said.allies ? name + " (allies)" : name, said.text, sideColour(said.slot), now, {}});
    }
  while (feed.size() > 60)
    feed.pop_front();
}

// The line a player is writing, with the people who will read it.
void Council::chatLine(Box b) {
  const bool writing = focus == Field::Chat;
  g.rect(b, 0x0d181b, .97f);
  g.border(b, writing ? gold : line);
  float x = b.x + 12;
  if (hasAllies()) {
    const Box who{b.x + 4, b.y + 4, 88, b.h - 8};
    button(who, toAllies ? "Allies" : "Everyone", [this] { toAllies = !toAllies; }, toAllies, "Who reads this   Tab");
    x = who.x + who.w + 10;
  }
  const float room = b.x + b.w - x - 12;
  if (writing) {
    std::string shown = words + "|";
    while (shown.size() > 1 && g.lengthRaw(shown, Font::Body) > room)
      shown.erase(0, 1);
    g.textRaw(x, b.centre().z, shown, cream);
  } else
    g.text(x, b.centre().z, "Enter to write", dim);
  hit({x, b.y, room, b.h}, [this] { talk(true); });
}

// Recent lines fade by themselves. All of them return while writing.
void Council::bulletins() {
  constexpr float usual = 420, widest = 560, high = 25, stay = 9;
  const bool writing = focus == Field::Chat, person = viewControl.active();
  const float left = person ? 26.f : page == Page::None || heroMode() ? 20.f : 428.f;
  float y = g.height - (person ? 128.f : 112.f);
  if (writing) {
    chatLine({left, y - 34, usual, 36});
    y -= 44;
  }
  int shown = 0;
  for (auto it = feed.rbegin(); it != feed.rend() && shown < (writing ? 9 : 5); ++it) {
    const float age = float(session.now() - it->time);
    if (!writing && age > stay)
      break;
    const float strength = writing ? 1.f : std::clamp(stay - age, 0.f, 1.f);
    // News of the match have no writer. What players say stays as it is.
    const bool news = it->who.empty();
    const auto said = news ? std::string(i18n::tr(it->text)) : it->text;
    const float name = news ? 0.f : g.length(it->who, Font::Bold) + 9;
    const Box row{left, y - high, std::clamp(name + g.lengthRaw(said) + 18, usual, widest), high};
    g.fade(row, 0x071013, .72f * strength, false, false);
    if (name > 0)
      g.text(row.x + 9, row.centre().z, it->who, it->colour, Font::Bold, Aln::Left, 0, strength);
    g.textRaw(row.x + 9 + name, row.centre().z, cut(said, row.w - name - 17, Font::Body), news ? it->colour : cream, Font::Body, Aln::Left, 0,
              strength);
    if (it->place && !person && !heroMode()) {
      if (row.has(mouse))
        g.border(row, gold, .5f * strength);
      hit(row, [this, at = *it->place] {
        follow = false;
        centre(at);
      }, "Go there");
      surfaces.push_back(row);
    }
    y -= high;
    ++shown;
  }
}

void Council::lobbyChat() {
  const float wide = std::min(430.f, g.width - 660), high = 268;
  if (wide < 240)
    return;
  const Box b{g.width - wide - 34, g.height - high - 34, wide, high};
  panel(b);
  g.label(b.x + 18, b.y + 24, "CHAT");
  float y = b.y + b.h - 70;
  int shown = 0;
  for (auto it = feed.rbegin(); it != feed.rend() && shown < 6; ++it) {
    if (it->who.empty())
      continue;
    g.text(b.x + 18, y, it->who, it->colour, Font::Bold);
    const float x = b.x + 18 + g.length(it->who, Font::Bold) + 9;
    g.textRaw(x, y, cut(it->text, b.x + wide - x - 16, Font::Body), cream);
    y -= 26;
    ++shown;
  }
  if (!shown)
    g.text(b.x + 18, y, "Say hello while everyone gets ready.", muted);
  chatLine({b.x + 14, b.y + b.h - 50, b.w - 28, 38});
}
}  // namespace battle::rts
