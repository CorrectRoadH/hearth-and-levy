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
#include <stdexcept>

namespace battle::platform {

struct GrayCanvas::Impl {
  HDC dc = nullptr;
  HBITMAP bitmap = nullptr;
  HGDIOBJ prev = nullptr;
  void* buf = nullptr;
  uint8_t* pixels = nullptr;
  int width = 0, height = 0;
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
  SelectObject(impl->dc, impl->prev);
  DeleteObject(impl->bitmap);
  DeleteDC(impl->dc);
  delete impl;
}

void GrayCanvas::drawFontRow(FontFamily family, FontWeight weight, int pixelSize,
                             int& x, int& y, int padX, int padY, int wrapX, GlyphBox out[128]) {
  const int w = weight == FontWeight::Semibold ? FW_SEMIBOLD
              : weight == FontWeight::Medium   ? FW_MEDIUM
                                               : FW_NORMAL;
  const wchar_t* face = family == FontFamily::Serif ? L"Georgia" : L"Segoe UI";
  HFONT font = CreateFontW(-pixelSize, 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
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
  DeleteObject(font);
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
