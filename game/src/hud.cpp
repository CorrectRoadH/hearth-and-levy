#include "hud.hpp"
#include "platform/raster.hpp"
#include "ui/i18n.hpp"
#include <format>

namespace battle {
namespace {
constexpr uint32_t ink = 0x101518, gold = 0xE2BD77, pale = 0xFCF1D9, blue = 0x73C4FF, red = 0xFF8A68;
}

Hud::Hud() : coverage(width * height) {
  raster = std::make_unique<platform::GrayCanvas>(coverage.data(), width, height);
  int x = 0, y = 0;
  for (int f = 0; f < 3; f++) {
    const int size = f == 0 ? 15 : f == 1 ? 24 : 13;
    platform::GlyphBox row[128]{};
    raster->drawFontRow(f == 1 ? platform::FontFamily::Serif : platform::FontFamily::Sans,
                        f == 1 ? platform::FontWeight::Regular : platform::FontWeight::Medium,
                        size, x, y, 4, 10, 0, row);
    for (int c = 32; c < 127; c++) chars[f][c] = {row[c].x, row[c].y, row[c].w, row[c].h};
  }
  raster->flush();
  dynStartY = y + 4;
  dynX = 0;
  dynY = dynStartY;
  dynRowH = 0;
  // Feathered disc for dust and impacts.
  for (int j = 0; j < 64; j++)
    for (int i = 0; i < 64; i++) {
      float a = (i - 31.5f) / 32, b = (j - 31.5f) / 32;
      float t = std::max(0.f, 1 - a * a - b * b);
      coverage[(height - 64 + j) * width + i] = uint8_t(t * t * t * 255);
    }
}
void Hud::rect(float x, float y, float w, float h, uint32_t c, float a) {
  sprites.push_back(
      {{x, y, w, h}, {}, {float(c >> 16) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255, a}});
}
void Hud::outline(float x, float y, float w, float h, uint32_t c, float a) {
  rect(x, y, w, 1, c, a);
  rect(x, y + h - 1, w, 1, c, a);
  rect(x, y, 1, h, c, a);
  rect(x + w - 1, y, 1, h, c, a);
}
Hud::~Hud() = default;

Hud::Glyph Hud::glyphFor(int font, uint32_t cp) {
  if (cp >= 32 && cp < 127) return chars[font][cp];
  if (cp < 32) return chars[font]['?'];
  const uint64_t key = (uint64_t(font) << 32) | uint64_t(cp);
  if (auto it = unicodeChars.find(key); it != unicodeChars.end()) return it->second;
  const int size = font == 0 ? 15 : font == 1 ? 24 : 13;
  const auto family = font == 1 ? platform::FontFamily::Serif : platform::FontFamily::Sans;
  const auto weight = font == 1 ? platform::FontWeight::Regular : platform::FontWeight::Medium;
  constexpr int dynMaxY = height - 68;
  auto gb = raster->drawGlyph(family, weight, size, cp, dynX, dynY, dynRowH, 4, 6, 0, dynMaxY);
  if (gb.w == 0) {
    unicodeChars.clear();
    raster->clearRows(dynStartY, dynMaxY);
    dynX = 0;
    dynY = dynStartY;
    dynRowH = 0;
    gb = raster->drawGlyph(family, weight, size, cp, dynX, dynY, dynRowH, 4, 6, 0, dynMaxY);
  }
  Glyph g = gb.w ? Glyph{gb.x, gb.y, gb.w, gb.h} : chars[font]['?'];
  unicodeChars.emplace(key, g);
  return g;
}

void Hud::text(float x, float y, const std::string& label, uint32_t c, int font, bool center) {
  if (center) {
    for (size_t i = 0; i < label.size();) {
      uint32_t cp = i18n::decodeUtf8(label, i);
      x -= glyphFor(font, cp).width * .5f;
    }
  }
  for (size_t i = 0; i < label.size();) {
    uint32_t cp = i18n::decodeUtf8(label, i);
    const auto g = glyphFor(font, cp);
    if (cp != ' ') {
      rect(std::round(x), std::round(y), float(g.width), float(g.height), c);
      auto& q = sprites.back();
      q.atlas[0] = float(g.x);
      q.atlas[1] = float(g.y);
      q.atlas[2] = float(g.width);
      q.atlas[3] = float(g.height);
    }
    x += g.width;
  }
}
iso_overlay Hud::draw(const Battle& sim, const Screen& screen, const Controls& ui) {
  sprites.clear();
  const float w = float(screen.w), h = float(screen.h), mid = w * .5f, ppm = h / screen.cam.view_height;
  const auto disc = [&](Point p, float r, uint32_t c, float alpha) {
    rect(p.x - r, p.z - r, r * 2, r * 2, c, alpha);
    auto& q = sprites.back();
    q.atlas[1] = height - 64;
    q.atlas[2] = 64;
    q.atlas[3] = 64;
  };
  for (const auto& fx : sim.impacts) {
    if (!fx.blocked) continue;
    float t = fx.age + step * sim.alpha;
    Point p = screen.project(fx.p, heightAt(fx.p.x, fx.p.z) + 1.27f);
    float strength = 1 - ease(t / .30f);
    disc(p,.08f*ppm,0xffe9bf,strength*.26f);
    for (int k = 0; k < (fx.blocked ? 8 : 4); k++) {
      float a = random(fx.seed + k) * 2 * pi;
      Point d{std::cos(a), std::sin(a)};
      Point point = p + d * (t * ppm * (1.3f + random(fx.seed + k + 77) * 1.62f));
      point.z += t * t * ppm * 4;
      float r = std::max(1.6f, .006f * ppm) * strength;
      disc(point, r * 2, 0xffb54f, strength);
      disc(point, r, 0xfff4bc, strength);
    }
  }
  for (const auto& u : sim.units) {
    if (u.running > .32f && u.alive() && u.seed < .28f) {
      auto p = screen.project(u.p - u.velocity * .15f, heightAt(u.p.x, u.p.z) + .145f);
      disc(p, .85f * ppm, 0xc89d74, .17f * u.running);
    }
    if (ui.show && u.selected && u.alive() && ppm > 34) {
      const auto p = screen.project(u.p, heightAt(u.p.x, u.p.z) + 2.16f);
      rect(p.x - 14, p.z, 28, 4, ink, .88f);
      rect(p.x - 13, p.z + 1, 26 * u.hp * .01f, 2, blue);
    }
  }
  const auto panel = [&](float x, float y, float a, float b) {
    rect(x, y, a, b, ink, .9f);
    outline(x, y, a, b, gold, .55f);
  };
  if (ui.show) {
    const int seconds = int(sim.time());
    panel(mid - 246, 16, 492, 62);
    rect(mid - 230, 65, 183, 3, pale, .17f);
    rect(mid + 47, 65, 183, 3, pale, .17f);
    const float friendly = 183.f * sim.alive[0] / sim.each, hostile = 183.f * sim.alive[1] / sim.each;
    rect(mid - 47 - friendly, 65, friendly, 3, blue);
    rect(mid + 47, 65, hostile, 3, red);
    text(mid - 228, 35, std::string(i18n::tr("AZURE")), blue);
    text(mid - 92, 27, std::to_string(sim.alive[0]), pale, 1, true);
    text(mid + 92, 27, std::to_string(sim.alive[1]), pale, 1, true);
    text(mid + 159, 35, std::string(i18n::tr("CRIMSON")), red);
    text(mid, 25, std::format("{:02}:{:02}", seconds / 60, seconds % 60), pale, 0, true);
    text(mid, 48, ui.paused ? std::string(i18n::tr("PAUSED")) : std::format("{:g}x", ui.speed), gold, 2, true);
    if (w > 920 && ui.fps > 0) {
      panel(w - 194, 16, 176, 48);
      text(w - 106, 22, i18n::trf("{:.0f} FPS    {:.2f} ms GPU", ui.fps, ui.gpu), pale, 2, true);
      text(w - 106, 41, i18n::trf("{} hits   {} blocks", sim.hits, sim.blocks), gold, 2, true);
    }
    if (ui.dragging) {
      const float left = std::min(ui.down.x, ui.mouse.x), top = std::min(ui.down.z, ui.mouse.z);
      float dx = std::abs(ui.down.x - ui.mouse.x), dy = std::abs(ui.down.z - ui.mouse.z);
      rect(left, top, dx, dy, blue, .14f);
      outline(left, top, dx, dy, 0x9ae7fd, .95f);
    }
    if (w >= 920 && h >= 480) {
      const float x = 24, y = h - 168;
      panel(x - 6, y - 6, 160, 160);
      for (int k = 1; k < 4; k++) {
        rect(x + 37 * k, y, 1, 148, gold, .14f);
        rect(x, y + 37 * k, 148, 1, gold, .14f);
      }
      for (const auto& u : sim.units)
        if (u.alive()) {
          rect(x + 73 + .81f * u.p.x, y + 73 + .81f * u.p.z, 2, 2, u.selected ? pale : u.side ? red : blue, .88f);
        }
      const auto& c = screen.cam;
      const float a = c.heading * pi / 4;
      for (int i = -20; i <= 20; i++)
        for (int side : {-1, 1})
          for (int edge = 0; edge < 2; edge++) {
            float dx = .405f * c.view_height * (w / h) * (edge ? side : i * .05f),
                  dz = .7015f * c.view_height * (edge ? i * .05f : side);
            float xx = .81f * float(c.target[0]) + dx * std::cos(a) + dz * std::sin(a);
            float yy = .81f * float(c.target[2]) - dx * std::sin(a) + dz * std::cos(a);
            if (std::abs(xx) < 74 && std::abs(yy) < 74) rect(x + 74 + xx, y + 74 + yy, 2, 2, pale, .8f);
          }
    }
    const int n = sim.selected();
    const float anchor = w < 1070 && w >= 920 ? mid + 78 : mid;
    panel(anchor - 309, h - 82, 618, 64);
    text(anchor, h - 72,
         n ? i18n::trf("{} SELECTED      Right click   Move      F   Attack move      H   Hold      C   Charge", n)
           : std::string(i18n::tr("Drag to select Azure      1 / 2 / 3   Wings      4   Entire army      Right click   Move")),
         pale, 0, true);
    text(anchor, h - 47,
         std::string(i18n::tr("WASD   Pan    Wheel   Zoom    Q/E   Turn    Space   Pause    +/-   Speed    R   Restart    Tab   Hide")),
         gold, 2, true);
    if (ui.attack || ui.flash > 0) {
      panel(mid - 146, 93, 292, 33);
      text(mid, 99, std::string(i18n::tr(ui.attack ? "Choose an attack destination" : ui.message)), pale, 0, true);
    }
  }
  if (sim.ended() && ui.show) {
    panel(mid - 166, h * .34f, 332, 84);
    text(mid, h * .34f + 12,
         std::string(i18n::tr(sim.alive[0]   ? "Azure victory"
                              : sim.alive[1] ? "Crimson victory"
                                             : "Draw")),
         pale, 1, true);
    text(mid, h * .34f + 51, std::string(i18n::tr("R    Start another battle")), gold, 0, true);
  }
  return {sizeof(iso_overlay), sprites.data(), uint32_t(sprites.size()), coverage.data(), width, height};
}
}  // namespace battle
