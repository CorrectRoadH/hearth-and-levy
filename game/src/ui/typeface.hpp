#pragma once
#include "outline.hpp"
#include <filesystem>
#include <span>

namespace battle {
// Reads glyph shapes and spacing from a TrueType file. All measures are in
// parts of the font size.
class Typeface {
 public:
  explicit Typeface(const std::filesystem::path& file);
  int glyph(char32_t character) const;
  float advance(int glyph) const;
  float kern(int left, int right) const;
  float capital() const { return capHeight; }
  // y points down and the baseline lies at zero.
  Outline outline(int glyph, float size) const;

 private:
  struct Table {
    size_t at = 0, size = 0;
  };
  std::vector<uint8_t> bytes;
  Table glyf, loca, hmtx, cmap, gpos;
  std::vector<size_t> pairLookups;
  int unitsPerEm = 1000, glyphs = 0, wideMetrics = 0;
  bool longOffsets = false;
  float capHeight = .7f;

  uint8_t u8(size_t at) const;
  int u16(size_t at) const;
  int i16(size_t at) const;
  uint32_t u32(size_t at) const;
  void trace(int glyph, Outline& out, std::span<const float, 6> place, int depth) const;
  void findPairs();
  int coverage(size_t at, int glyph) const;
  int category(size_t at, int glyph) const;
};
}  // namespace battle
