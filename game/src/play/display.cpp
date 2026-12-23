#include "display.hpp"
#include "platform/system.hpp"
#include "base/check.hpp"
#include <algorithm>
#include <thread>

namespace battle {
Display::Display(Window& w, iso_engine* e, Preferences& p, std::filesystem::path f)
    : window(w), engine(e), chosen(p), saved(p), seen(p), file(std::move(f)), asked(p.fullscreen), covered(w.fullscreen()) {}

Display::~Display() {
  if (!(chosen == saved))
    chosen.write(file);
}

void Display::update() {
  if (chosen.fullscreen != asked)
    window.fullscreen(asked = chosen.fullscreen);
  // The desktop may take its time, refuse, or change its mind later.
  if (const bool now = window.fullscreen(); now != covered)
    covered = chosen.fullscreen = asked = now;
  if (!covered && !window.minimised()) {
    chosen.maximised = window.maximised();
    if (const auto plain = window.restored(); !chosen.maximised && plain.w > 0 && plain.h > 0) {
      chosen.width = plain.w;
      chosen.height = plain.h;
    }
  }
  if (vsync != int(chosen.vsync))
    game::check(iso_engine_set_vsync(engine, vsync = chosen.vsync));
  if (detail != chosen.detail)
    game::check(iso_engine_set_detail(engine, float(detail = chosen.detail) / 100.f));
  const auto now = Clock::now();
  if (!(chosen == seen)) {
    seen = chosen;
    changed = now;
  }
  // A window that is being dragged settles first.
  if (!(chosen == saved) && now - changed > std::chrono::seconds(1)) {
    chosen.write(file);
    saved = chosen;
  }
}

void Display::pace() {
  constexpr int background = 30;
  const int limit = window.focused() ? chosen.frameLimit : std::min(chosen.frameLimit ? chosen.frameLimit : background, background);
  auto now = Clock::now();
  if (limit > 0) {
    const auto due = frame + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1. / limit));
    if (const double wait = std::chrono::duration<double>(due - now).count(); wait > .0017)
      platform::rest(wait - .0012);
    while ((now = Clock::now()) < due)
      std::this_thread::yield();
    // Keep an even beat, unless a frame came late.
    frame = now - due < std::chrono::milliseconds(2) ? due : now;
  } else
    frame = now;
}
}  // namespace battle
