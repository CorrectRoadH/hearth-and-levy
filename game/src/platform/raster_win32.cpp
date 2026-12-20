#include "platform/raster.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <map>
#include <stdexcept>
#include <tuple>

namespace battle::platform {

struct GrayCanvas::Impl {
  HDC dc = nullptr;
  HBITMAP bitmap = nullptr;
  HGDIOBJ prev = nullptr;
  void* buf = nullptr;
  uint8_t* pixels = nullptr;
  int width = 0, height = 0;
  std::map<std::tuple<int, int, int>, HFONT> fonts;

  HFONT fontFor(FontFamily family, FontWeight weight, int pixelSize) {
    auto key = std::make_tuple(int(family), int(weight), pixelSize);
    if (auto it = fonts.find(key); it != fonts.end()) return it->second;
    const int w = weight == FontWeight::Semibold ? FW_SEMIBOLD
                : weight == FontWeight::Medium   ? FW_MEDIUM
                                                 : FW_NORMAL;
    const wchar_t* face = family == FontFamily::Serif ? L"Georgia" : L"Segoe UI";
    HFONT font = CreateFontW(-pixelSize, 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    fonts.emplace(key, font);
    return font;
  }
};

GrayCanvas::GrayCanvas(uint8_t* pixels, int width, int height) : impl(new Impl) {
  impl->pixels = pixels;
  impl->width = width;
  impl->height = height;
  impl->dc = CreateCompatibleDC(nullptr);
  BITMAPINFO info{};
  info.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB};
  impl->bitmap = CreateDIBSection(impl->dc, &info, DIB_RGB_COLORS, &impl->buf, nullptr, 0);
  if (!impl->bitmap) {
    DeleteDC(impl->dc);
    delete impl;
    impl = nullptr;
    throw std::runtime_error("Could not create the interface atlas.");
  }
  impl->prev = SelectObject(impl->dc, impl->bitmap);
  std::memset(impl->buf, 0, size_t(width) * size_t(height) * 4);
  SetBkMode(impl->dc, TRANSPARENT);
  SetTextColor(impl->dc, RGB(255, 255, 255));
  SelectObject(impl->dc, GetStockObject(NULL_PEN));
}

GrayCanvas::~GrayCanvas() {
  if (!impl) return;
  for (auto& [k, f] : impl->fonts) DeleteObject(f);
  SelectObject(impl->dc, impl->prev);
  DeleteObject(impl->bitmap);
  DeleteDC(impl->dc);
  delete impl;
}

GlyphBox GrayCanvas::drawGlyph(FontFamily family, FontWeight weight, int pixelSize, uint32_t codepoint,
                               int& x, int& y, int& rowH, int padX, int padY, int wrapX, int maxY) {
  HFONT font = impl->fontFor(family, weight, pixelSize);
  HGDIOBJ old = SelectObject(impl->dc, font);
  wchar_t utf16[2]{};
  int utf16Len = 0;
  if (codepoint <= 0xFFFF) {
    utf16[0] = wchar_t(codepoint);
    utf16Len = 1;
  } else if (codepoint <= 0x10FFFF) {
    uint32_t cp = codepoint - 0x10000;
    utf16[0] = wchar_t(0xD800 + (cp >> 10));
    utf16[1] = wchar_t(0xDC00 + (cp & 0x3FF));
    utf16Len = 2;
  } else {
    utf16[0] = L'?';
    utf16Len = 1;
  }
  SIZE s{};
  GetTextExtentPoint32W(impl->dc, utf16, utf16Len, &s);
  const int cw = std::max(1, int(s.cx));
  const int ch = std::max(1, int(s.cy));
  if (x + cw + padX >= impl->width) {
    x = wrapX;
    y += std::max(rowH, ch) + padY;
    rowH = 0;
  }
  if (y + ch + 1 >= maxY) {
    SelectObject(impl->dc, old);
    return {};
  }
  rowH = std::max(rowH, ch);
  GlyphBox box{x, y, cw, ch};
  TextOutW(impl->dc, x, y, utf16, utf16Len);
  SelectObject(impl->dc, old);
  GdiFlush();
  auto* bytes = static_cast<uint8_t*>(impl->buf);
  const int copyW = std::min(cw + 2, impl->width - x);
  const int copyH = std::min(ch + 2, impl->height - y);
  for (int row = 0; row < copyH; ++row) {
    const size_t base = size_t(y + row) * size_t(impl->width) + size_t(x);
    for (int col = 0; col < copyW; ++col) impl->pixels[base + col] = bytes[(base + col) * 4];
  }
  x += cw + padX;
  return box;
}

void GrayCanvas::drawFontRow(FontFamily family, FontWeight weight, int pixelSize,
                             int& x, int& y, int padX, int padY, int wrapX, GlyphBox out[128]) {
  HFONT font = impl->fontFor(family, weight, pixelSize);
  HGDIOBJ old = SelectObject(impl->dc, font);
  int h = 0;
  for (int ch = 32; ch < 127; ++ch) {
    wchar_t letter = wchar_t(ch);
    SIZE s{};
    GetTextExtentPoint32W(impl->dc, &letter, 1, &s);
    if (x + s.cx + padX >= impl->width) {
      x = wrapX;
      y += (h ? h : pixelSize) + padY;
      h = 0;
    }
    h = std::max(h, int(s.cy));
    out[ch] = {x, y, int(s.cx), int(s.cy)};
    TextOutW(impl->dc, x, y, &letter, 1);
    x += int(s.cx) + padX;
  }
  x = wrapX;
  y += (h ? h : pixelSize) + padY;
  SelectObject(impl->dc, old);
}

void GrayCanvas::clearRows(int y0, int y1) {
  y0 = std::clamp(y0, 0, impl->height);
  y1 = std::clamp(y1, y0, impl->height);
  if (y1 <= y0) return;
  const size_t start = size_t(y0) * size_t(impl->width);
  const size_t count = size_t(y1 - y0) * size_t(impl->width);
  std::memset(impl->pixels + start, 0, count);
  std::memset(static_cast<uint8_t*>(impl->buf) + start * 4, 0, count * 4);
}

void GrayCanvas::setOrigin(int ox, int oy) {
  SetViewportOrgEx(impl->dc, ox, oy, nullptr);
}

void GrayCanvas::setFill(bool white) {
  SelectObject(impl->dc, GetStockObject(white ? WHITE_BRUSH : BLACK_BRUSH));
}

void GrayCanvas::fillPolygon(std::initializer_list<RasterPoint> pts) {
  POINT tmp[32];
  int n = 0;
  for (auto p : pts) tmp[n++] = {p.x, p.y};
  Polygon(impl->dc, tmp, n);
}

void GrayCanvas::fillRect(int l, int t, int r, int b) {
  Rectangle(impl->dc, l, t, r, b);
}

void GrayCanvas::fillOval(int l, int t, int r, int b) {
  Ellipse(impl->dc, l, t, r, b);
}

bool GrayCanvas::loadAppIconRGBA(uint8_t* dst, int dstWidth, int dstX, int dstY, int size) {
  auto icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101),
                                            IMAGE_ICON, size, size, LR_DEFAULTCOLOR));
  if (!icon) return false;
  bool ok = DrawIconEx(impl->dc, 0, 0, icon, size, size, 0, nullptr, DI_NORMAL) != 0;
  GdiFlush();
  for (int j = 0; j < size; ++j)
    for (int i = 0; i < size; ++i) {
      auto* src = static_cast<uint8_t*>(impl->buf) + 4 * (j * impl->width + i);
      auto* out = dst + 4 * ((dstY + j) * dstWidth + dstX + i);
      out[3] = src[3];
      for (int k = 0; k < 3; ++k) out[k] = src[3] ? uint8_t(std::min(255, src[2 - k] * 255 / src[3])) : 0;
    }
  DestroyIcon(icon);
  std::memset(impl->buf, 0, size_t(impl->width) * size_t(size) * 4);
  return ok;
}

void GrayCanvas::flush() {
  GdiFlush();
  auto* bytes = static_cast<uint8_t*>(impl->buf);
  const size_t total = size_t(impl->width) * size_t(impl->height);
  for (size_t i = 0; i < total; ++i) impl->pixels[i] = bytes[i * 4];
}

}  // namespace battle::platform
