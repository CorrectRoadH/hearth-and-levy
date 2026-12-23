#include "typeface.hpp"
#include <bit>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace battle {
uint8_t Typeface::u8(size_t at) const {
  if (at >= bytes.size())
    throw std::runtime_error("Damaged font");
  return bytes[at];
}
int Typeface::u16(size_t at) const { return u8(at) << 8 | u8(at + 1); }
int Typeface::i16(size_t at) const { return int16_t(u16(at)); }
uint32_t Typeface::u32(size_t at) const { return uint32_t(u16(at)) << 16 | uint32_t(u16(at + 2)); }

Typeface::Typeface(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in)
    throw std::runtime_error("Missing font " + file.string());
  bytes.assign(std::istreambuf_iterator<char>(in), {});
  Table head, hhea, maxp, os2;
  for (int i = 0; i < u16(4); ++i) {
    const size_t at = 12 + size_t(i) * 16;
    const Table table{u32(at + 8), u32(at + 12)};
    const auto is = [&](const char* tag) { return u8(at + 3) && !std::memcmp(bytes.data() + at, tag, 4); };
    for (auto [tag, target] : {std::pair{"head", &head}, {"hhea", &hhea}, {"maxp", &maxp}, {"hmtx", &hmtx},
                               {"glyf", &glyf}, {"loca", &loca}, {"cmap", &cmap}, {"GPOS", &gpos}, {"OS/2", &os2}})
      if (is(tag))
        *target = table;
  }
  if (!head.size || !hhea.size || !maxp.size || !hmtx.size || !glyf.size || !loca.size || !cmap.size)
    throw std::runtime_error("Unsupported font " + file.string());
  unitsPerEm = u16(head.at + 18);
  longOffsets = i16(head.at + 50) != 0;
  glyphs = u16(maxp.at + 4);
  wideMetrics = u16(hhea.at + 34);
  if (unitsPerEm < 16 || !glyphs || !wideMetrics)
    throw std::runtime_error("Unsupported font " + file.string());
  if (os2.size >= 90 && u16(os2.at) >= 2)
    capHeight = float(i16(os2.at + 88)) / float(unitsPerEm);
  if (gpos.size)
    findPairs();
}
int Typeface::glyph(char32_t c) const {
  for (int i = 0; i < u16(cmap.at + 2); ++i) {
    const size_t record = cmap.at + 4 + size_t(i) * 8;
    const size_t at = cmap.at + u32(record + 4);
    // The table for the Basic Multilingual Plane covers all interface text.
    if (u16(record) != 3 || u16(record + 2) != 1 || u16(at) != 4 || c > 0xffff)
      continue;
    const size_t doubled = size_t(u16(at + 6));
    for (size_t k = 0; k < doubled; k += 2) {
      if (u16(at + 14 + k) < int(c))
        continue;
      const size_t starts = at + 16 + doubled, deltas = starts + doubled, ranges = deltas + doubled;
      if (u16(starts + k) > int(c))
        return 0;
      const int range = u16(ranges + k);
      if (!range)
        return (int(c) + u16(deltas + k)) & 0xffff;
      const int id = u16(ranges + k + size_t(range) + 2 * size_t(int(c) - u16(starts + k)));
      return id ? (id + u16(deltas + k)) & 0xffff : 0;
    }
  }
  return 0;
}
float Typeface::advance(int glyph) const {
  const int row = std::min(glyph, wideMetrics - 1);
  return float(u16(hmtx.at + size_t(row) * 4)) / float(unitsPerEm);
}
Outline Typeface::outline(int glyph, float size) const {
  Outline shape;
  const float scale = size / float(unitsPerEm);
  trace(glyph, shape, std::array{scale, 0.f, 0.f, -scale, 0.f, 0.f}, 0);
  return shape;
}
void Typeface::trace(int glyph, Outline& out, std::span<const float, 6> m, int depth) const {
  if (glyph < 0 || glyph >= glyphs || depth > 5)
    return;
  const auto offset = [&](int id) {
    return longOffsets ? size_t(u32(loca.at + size_t(id) * 4)) : size_t(u16(loca.at + size_t(id) * 2)) * 2;
  };
  size_t at = offset(glyph);
  if (at == offset(glyph + 1))
    return;  // a space
  at += glyf.at;
  const int contours = i16(at);
  at += 10;
  const auto place = [&](float x, float y) {
    return Point{m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]};
  };
  if (contours < 0) {
    // Accented letters and similar glyphs refer to their parts.
    for (int flags = 32; flags & 32;) {
      flags = u16(at);
      const int part = u16(at + 2);
      at += 4;
      float dx = 0, dy = 0;
      if (flags & 1) {
        dx = float(i16(at));
        dy = float(i16(at + 2));
        at += 4;
      } else {
        dx = float(int8_t(u8(at)));
        dy = float(int8_t(u8(at + 1)));
        at += 2;
      }
      std::array<float, 4> turn{1, 0, 0, 1};
      const auto fraction = [&] {
        at += 2;
        return float(i16(at - 2)) / 16384.f;
      };
      if (flags & 8) {
        turn[0] = turn[3] = fraction();
      } else if (flags & 64) {
        turn[0] = fraction();
        turn[3] = fraction();
      } else if (flags & 128) {
        for (float& v : turn)
          v = fraction();
      }
      const Point origin = place(dx, dy);
      trace(part, out,
            std::array{m[0] * turn[0] + m[2] * turn[1], m[1] * turn[0] + m[3] * turn[1],
                       m[0] * turn[2] + m[2] * turn[3], m[1] * turn[2] + m[3] * turn[3], origin.x, origin.z},
            depth + 1);
    }
    return;
  }
  std::vector<int> ends;
  for (int i = 0; i < contours; ++i, at += 2)
    ends.push_back(u16(at));
  const int count = ends.empty() ? 0 : ends.back() + 1;
  at += 2 + size_t(u16(at));  // instructions
  struct Node {
    float x = 0, y = 0;
    uint8_t flags = 0;
    bool on() const { return flags & 1; }
  };
  std::vector<Node> nodes(static_cast<size_t>(count));
  for (int i = 0; i < count;) {
    const uint8_t flags = u8(at++);
    const int repeat = flags & 8 ? u8(at++) : 0;
    for (int k = 0; k <= repeat && i < count; ++k)
      nodes[size_t(i++)].flags = flags;
  }
  const auto coordinates = [&](float Node::*axis, int brief, int same) {
    int value = 0;
    for (auto& node : nodes) {
      if (node.flags & brief) {
        const int step_ = u8(at++);
        value += node.flags & same ? step_ : -step_;
      } else if (!(node.flags & same)) {
        value += i16(at);
        at += 2;
      }
      node.*axis = float(value);
    }
  };
  coordinates(&Node::x, 2, 16);
  coordinates(&Node::y, 4, 32);
  int begin = 0;
  for (int end : ends) {
    const int n = end - begin + 1;
    if (n < 2) {
      begin = end + 1;
      continue;
    }
    const auto node = [&](int i) -> const Node& { return nodes[size_t(begin + (i + n) % n)]; };
    const auto spot = [&](const Node& v) { return place(v.x, v.y); };
    const auto between = [&](const Node& a, const Node& b) { return place((a.x + b.x) * .5f, (a.y + b.y) * .5f); };
    // Two curve points in a row imply a point on the outline between them.
    int first = 0;
    while (first < n && !node(first).on())
      ++first;
    const bool none = first == n;
    if (none)
      first = 0;
    out.move(none ? between(node(n - 1), node(0)) : spot(node(first)));
    for (int i = none ? 0 : 1; i < n + (none ? 0 : 1); ++i) {
      const Node& v = node(first + i);
      if (v.on()) {
        out.line(spot(v));
        continue;
      }
      const Node& next = node(first + i + 1);
      out.curve(spot(v), next.on() ? spot(next) : between(v, next));
      i += next.on();
    }
    out.close();
    begin = end + 1;
  }
}

// --- Kerning ------------------------------------------------------------------

void Typeface::findPairs() {
  const size_t features = gpos.at + size_t(u16(gpos.at + 6)), lookups = gpos.at + size_t(u16(gpos.at + 8));
  std::vector<int> wanted;
  for (int i = 0; i < u16(features); ++i) {
    const size_t record = features + 2 + size_t(i) * 6;
    if (u32(record) != 0x6b65726e)  // kern
      continue;
    const size_t feature = features + size_t(u16(record + 4));
    for (int k = 0; k < u16(feature + 2); ++k) {
      const int id = u16(feature + 4 + size_t(k) * 2);
      if (std::ranges::find(wanted, id) == wanted.end())
        wanted.push_back(id);
    }
  }
  for (int id : wanted) {
    const size_t lookup = lookups + size_t(u16(lookups + 2 + size_t(id) * 2));
    const int type = u16(lookup);
    for (int k = 0; k < u16(lookup + 4); ++k) {
      size_t table = lookup + size_t(u16(lookup + 6 + size_t(k) * 2));
      int kind = type;
      if (type == 9) {
        kind = u16(table + 2);
        table += u32(table + 4);
      }
      // Only the plain horizontal advance of the first glyph matters here.
      if (kind == 2 && u16(table + 4) & 4)
        pairLookups.push_back(table);
    }
  }
}
int Typeface::coverage(size_t at, int glyph) const {
  const int count = u16(at + 2);
  if (u16(at) == 1) {
    for (int i = 0; i < count; ++i)
      if (u16(at + 4 + size_t(i) * 2) == glyph)
        return i;
    return -1;
  }
  for (int i = 0; i < count; ++i) {
    const size_t range = at + 4 + size_t(i) * 6;
    if (glyph >= u16(range) && glyph <= u16(range + 2))
      return u16(range + 4) + glyph - u16(range);
  }
  return -1;
}
int Typeface::category(size_t at, int glyph) const {
  if (u16(at) == 1) {
    const int first = u16(at + 2);
    return glyph >= first && glyph < first + u16(at + 4) ? u16(at + 6 + size_t(glyph - first) * 2) : 0;
  }
  for (int i = 0; i < u16(at + 2); ++i) {
    const size_t range = at + 4 + size_t(i) * 6;
    if (glyph >= u16(range) && glyph <= u16(range + 2))
      return u16(range + 4);
  }
  return 0;
}
float Typeface::kern(int left, int right) const {
  for (size_t table : pairLookups) {
    const int index = coverage(table + size_t(u16(table + 2)), left);
    if (index < 0)
      continue;
    const int first = u16(table + 4), second = u16(table + 6);
    const size_t before = 2 * size_t(std::popcount(unsigned(first) & 3u));
    const size_t record = 2 * size_t(std::popcount(unsigned(first)) + std::popcount(unsigned(second)));
    if (u16(table) == 1) {
      const size_t pairs = table + size_t(u16(table + 10 + size_t(index) * 2));
      for (int i = 0; i < u16(pairs); ++i) {
        const size_t pair = pairs + 2 + size_t(i) * (2 + record);
        if (u16(pair) == right)
          return float(i16(pair + 2 + before)) / float(unitsPerEm);
      }
    } else {
      const int a = category(table + size_t(u16(table + 8)), left);
      const int b = category(table + size_t(u16(table + 10)), right);
      const size_t width = size_t(u16(table + 14));
      if (a < u16(table + 12) && b < int(width))
        return float(i16(table + 16 + (size_t(a) * width + size_t(b)) * record + before)) / float(unitsPerEm);
    }
  }
  return 0;
}
}  // namespace battle
