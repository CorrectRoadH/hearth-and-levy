#pragma once
#include <cstdint>
#include <initializer_list>

namespace battle::platform {

struct GlyphBox {
  int x = 0, y = 0, w = 0, h = 0;
};
struct RasterPoint {
  int x = 0, y = 0;
};

enum class FontFamily { Sans, Serif };
enum class FontWeight { Regular, Medium, Semibold };

// 8-bit grayscale offscreen canvas backed by native OS typography and vector drawing.
class GrayCanvas {
 public:
  GrayCanvas(uint8_t* pixels, int width, int height);
  ~GrayCanvas();
  GrayCanvas(const GrayCanvas&) = delete;
  GrayCanvas& operator=(const GrayCanvas&) = delete;

  // Draws ASCII 32..126 into the canvas, updating cursor (x, y) and writing glyph boxes.
  void drawFontRow(FontFamily family, FontWeight weight, int pixelSize,
                   int& x, int& y, int padX, int padY, int wrapX, GlyphBox out[128]);

  // Draws a single Unicode code point on demand into the dynamic region [minY, maxY).
  // Returns {0,0,0,0} if the region is full (caller may clear & reset shelf).
  GlyphBox drawGlyph(FontFamily family, FontWeight weight, int pixelSize, uint32_t codepoint,
                     int& x, int& y, int& rowH, int padX, int padY, int wrapX, int maxY);

  // Clears a horizontal strip [y0, y1) in both backing buffer and pixels (used when resetting dynamic shelf).
  void clearRows(int y0, int y1);

  void setOrigin(int ox, int oy);
  void setFill(bool white);
  void fillPolygon(std::initializer_list<RasterPoint> pts);
  void fillRect(int l, int t, int r, int b);
  void fillOval(int l, int t, int r, int b);

  // Draws the embedded application icon into straight-RGBA destination buffer if available.
  bool loadAppIconRGBA(uint8_t* dst, int dstWidth, int dstX, int dstY, int size);

  void flush();

 private:
  struct Impl;
  Impl* impl = nullptr;
};

}  // namespace battle::platform
