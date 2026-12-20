#include "platform/raster.hpp"

#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <stdexcept>
#include <tuple>

namespace battle::platform {

struct GrayCanvas::Impl {
  CGContextRef ctx = nullptr;
  CGColorRef white = nullptr;
  uint8_t* pixels = nullptr;
  int width = 0, height = 0;
  int ox = 0, oy = 0;
  bool fillWhite = true;
  std::map<std::tuple<int, int, int>, CTFontRef> fonts;

  CTFontRef fontFor(FontFamily family, FontWeight weight, int pixelSize) {
    auto key = std::make_tuple(int(family), int(weight), pixelSize);
    if (auto it = fonts.find(key); it != fonts.end()) return it->second;
    CFStringRef fontName = family == FontFamily::Serif ? CFSTR("Georgia")
                         : weight == FontWeight::Regular ? CFSTR("HelveticaNeue")
                         : CFSTR("HelveticaNeue-Medium");
    CTFontRef font = CTFontCreateWithName(fontName, CGFloat(pixelSize) * 0.92, nullptr);
    fonts.emplace(key, font);
    return font;
  }
};

GrayCanvas::GrayCanvas(uint8_t* pixels, int width, int height) : impl(new Impl) {
  impl->pixels = pixels;
  impl->width = width;
  impl->height = height;
  std::memset(pixels, 0, size_t(width) * size_t(height));
  CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
  impl->ctx = CGBitmapContextCreate(pixels, width, height, 8, width, gray, kCGImageAlphaNone);
  if (!impl->ctx) {
    CGColorSpaceRelease(gray);
    delete impl;
    impl = nullptr;
    throw std::runtime_error("Could not create the interface atlas.");
  }
  CGContextSetAllowsAntialiasing(impl->ctx, true);
  CGContextSetShouldAntialias(impl->ctx, true);
  CGContextSetAllowsFontSmoothing(impl->ctx, false);
  CGFloat comp[2] = {1.0, 1.0};
  impl->white = CGColorCreate(gray, comp);
  CGColorSpaceRelease(gray);
}

GrayCanvas::~GrayCanvas() {
  if (!impl) return;
  for (auto& [k, f] : impl->fonts) CFRelease(f);
  if (impl->white) CGColorRelease(impl->white);
  if (impl->ctx) CGContextRelease(impl->ctx);
  delete impl;
}

GlyphBox GrayCanvas::drawGlyph(FontFamily family, FontWeight weight, int pixelSize, uint32_t codepoint,
                               int& x, int& y, int& rowH, int padX, int padY, int wrapX, int maxY) {
  CTFontRef baseFont = impl->fontFor(family, weight, pixelSize);
  UniChar utf16[2]{};
  CFIndex utf16Len = 0;
  if (codepoint <= 0xFFFF) {
    utf16[0] = UniChar(codepoint);
    utf16Len = 1;
  } else if (codepoint <= 0x10FFFF) {
    uint32_t cp = codepoint - 0x10000;
    utf16[0] = UniChar(0xD800 + (cp >> 10));
    utf16[1] = UniChar(0xDC00 + (cp & 0x3FF));
    utf16Len = 2;
  } else {
    utf16[0] = '?';
    utf16Len = 1;
  }
  CFStringRef str = CFStringCreateWithCharacters(nullptr, utf16, utf16Len);
  CTFontRef drawFont = codepoint >= 128 ? CTFontCreateForString(baseFont, str, CFRangeMake(0, utf16Len)) : baseFont;
  if (!drawFont) drawFont = baseFont;
  const CGFloat ascent = std::max(CTFontGetAscent(baseFont), CTFontGetAscent(drawFont));
  const CGFloat descent = std::max(CTFontGetDescent(baseFont), CTFontGetDescent(drawFont));
  const int lineH = std::max(pixelSize, int(std::ceil(ascent + descent)) + 2);

  const void* keys[] = {kCTFontAttributeName, kCTForegroundColorAttributeName};
  const void* vals[] = {drawFont, impl->white};
  CFDictionaryRef attrs = CFDictionaryCreate(nullptr, keys, vals, 2, &kCFTypeDictionaryKeyCallBacks,
                                             &kCFTypeDictionaryValueCallBacks);
  CFAttributedStringRef astr = CFAttributedStringCreate(nullptr, str, attrs);
  CTLineRef line = CTLineCreateWithAttributedString(astr);
  double adv = CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr);
  int cw = std::max(1, int(std::ceil(adv)));

  if (x + cw + padX >= impl->width) {
    x = wrapX;
    y += std::max(rowH, lineH) + padY;
    rowH = 0;
  }
  if (y + lineH + 1 >= maxY) {
    CFRelease(line);
    CFRelease(astr);
    CFRelease(attrs);
    if (drawFont != baseFont) CFRelease(drawFont);
    CFRelease(str);
    return {};
  }
  rowH = std::max(rowH, lineH);
  GlyphBox box{x, y, cw, lineH};
  CGContextSetTextMatrix(impl->ctx, CGAffineTransformIdentity);
  CGContextSetTextPosition(impl->ctx, CGFloat(x), CGFloat(impl->height - y) - ascent - 1.0);
  CTLineDraw(line, impl->ctx);
  CFRelease(line);
  CFRelease(astr);
  CFRelease(attrs);
  if (drawFont != baseFont) CFRelease(drawFont);
  CFRelease(str);
  x += cw + padX;
  return box;
}

void GrayCanvas::drawFontRow(FontFamily family, FontWeight weight, int pixelSize,
                             int& x, int& y, int padX, int padY, int wrapX, GlyphBox out[128]) {
  int rowH = 0;
  for (int ch = 32; ch < 127; ++ch) {
    out[ch] = drawGlyph(family, weight, pixelSize, uint32_t(ch), x, y, rowH, padX, padY, wrapX, impl->height);
  }
  x = wrapX;
  y += std::max(rowH, pixelSize) + padY;
}

void GrayCanvas::clearRows(int y0, int y1) {
  y0 = std::clamp(y0, 0, impl->height);
  y1 = std::clamp(y1, y0, impl->height);
  if (y1 > y0) std::memset(impl->pixels + size_t(y0) * size_t(impl->width), 0, size_t(y1 - y0) * size_t(impl->width));
}

void GrayCanvas::setOrigin(int ox, int oy) {
  impl->ox = ox;
  impl->oy = oy;
}

void GrayCanvas::setFill(bool white) {
  impl->fillWhite = white;
  CGContextSetGrayFillColor(impl->ctx, white ? 1.0 : 0.0, 1.0);
}

void GrayCanvas::fillPolygon(std::initializer_list<RasterPoint> pts) {
  if (pts.size() == 0) return;
  CGContextSaveGState(impl->ctx);
  CGContextTranslateCTM(impl->ctx, CGFloat(impl->ox), CGFloat(impl->height - impl->oy));
  CGContextScaleCTM(impl->ctx, 1.0, -1.0);
  CGContextSetGrayFillColor(impl->ctx, impl->fillWhite ? 1.0 : 0.0, 1.0);
  CGContextBeginPath(impl->ctx);
  bool first = true;
  for (auto p : pts) {
    if (first) {
      CGContextMoveToPoint(impl->ctx, p.x, p.y);
      first = false;
    } else {
      CGContextAddLineToPoint(impl->ctx, p.x, p.y);
    }
  }
  CGContextClosePath(impl->ctx);
  CGContextFillPath(impl->ctx);
  CGContextRestoreGState(impl->ctx);
}

void GrayCanvas::fillRect(int l, int t, int r, int b) {
  CGContextSaveGState(impl->ctx);
  CGContextTranslateCTM(impl->ctx, CGFloat(impl->ox), CGFloat(impl->height - impl->oy));
  CGContextScaleCTM(impl->ctx, 1.0, -1.0);
  CGContextSetGrayFillColor(impl->ctx, impl->fillWhite ? 1.0 : 0.0, 1.0);
  CGContextFillRect(impl->ctx, CGRectMake(l, t, r - l, b - t));
  CGContextRestoreGState(impl->ctx);
}

void GrayCanvas::fillOval(int l, int t, int r, int b) {
  CGContextSaveGState(impl->ctx);
  CGContextTranslateCTM(impl->ctx, CGFloat(impl->ox), CGFloat(impl->height - impl->oy));
  CGContextScaleCTM(impl->ctx, 1.0, -1.0);
  CGContextSetGrayFillColor(impl->ctx, impl->fillWhite ? 1.0 : 0.0, 1.0);
  CGContextFillEllipseInRect(impl->ctx, CGRectMake(l, t, r - l, b - t));
  CGContextRestoreGState(impl->ctx);
}

bool GrayCanvas::loadAppIconRGBA(uint8_t*, int, int, int, int) {
  return false;
}

void GrayCanvas::flush() {
  CGContextFlush(impl->ctx);
}

}  // namespace battle::platform
