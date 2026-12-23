#include "outline.hpp"

namespace battle {
void Outline::move(Point p) {
  close();
  first = last = p;
}
void Outline::line(Point p) {
  if (!(p == last))
    edges.push_back({last, p});
  last = p;
}
void Outline::curve(Point control, Point p) {
  // Split until the chord stays within a small part of a pixel.
  const Point bend = last - control * 2 + p;
  const int pieces = std::clamp(int(std::sqrt(std::sqrt(bend.sq()) * 2.5f)) + 1, 2, 24);
  const Point from = last;
  for (int i = 1; i <= pieces; ++i) {
    const float t = float(i) / float(pieces), u = 1 - t;
    line(from * (u * u) + control * (2 * u * t) + p * (t * t));
  }
}
void Outline::close() {
  if (!(last == first))
    edges.push_back({last, first});
  last = first;
}
void Outline::polygon(std::initializer_list<Point> points) {
  bool started = false;
  for (Point p : points) {
    if (started)
      line(p);
    else
      move(p);
    started = true;
  }
  close();
}
void Outline::rectangle(float left, float top, float right, float bottom) {
  polygon({{left, top}, {right, top}, {right, bottom}, {left, bottom}});
}
void Outline::ellipse(float left, float top, float right, float bottom) {
  const Point centre{(left + right) * .5f, (top + bottom) * .5f};
  const Point radius{(right - left) * .5f, (bottom - top) * .5f};
  constexpr int sides = 48;
  for (int i = 0; i < sides; ++i) {
    const float a = 2 * pi * float(i) / sides;
    const Point p = centre + Point{radius.x * std::cos(a), radius.z * std::sin(a)};
    if (i)
      line(p);
    else
      move(p);
  }
  close();
}
void Outline::transform(float scale, Point offset) {
  for (auto& [a, b] : edges) {
    a = a * scale + offset;
    b = b * scale + offset;
  }
  first = first * scale + offset;
  last = last * scale + offset;
}
void Outline::bounds(Point& low, Point& high) const {
  low = {1e9f, 1e9f};
  high = {-1e9f, -1e9f};
  for (const auto& edge : edges)
    for (Point p : {edge.a, edge.b}) {
      low = {std::min(low.x, p.x), std::min(low.z, p.z)};
      high = {std::max(high.x, p.x), std::max(high.z, p.z)};
    }
}
void Outline::clear() {
  edges.clear();
  first = last = {};
}

// Every edge adds the signed area to its right. A running sum along each row
// then gives the covered part of a pixel.
void Outline::paint(Coverage picture, int left, int top, int width, int height, bool cut) const {
  if (width <= 0 || height <= 0)
    return;
  const int stride = width + 2;
  std::vector<float> area(size_t(stride) * size_t(height));
  for (const auto& edge : edges) {
    Point a = edge.a, b = edge.b;
    if (a.z == b.z)
      continue;
    const float sign = a.z < b.z ? 1.f : -1.f;
    if (sign < 0)
      std::swap(a, b);
    const float slope = (b.x - a.x) / (b.z - a.z);
    const int start = std::max(0, int(std::floor(a.z)));
    const int stop = std::min(height, int(std::ceil(b.z)));
    for (int y = start; y < stop; ++y) {
      const float from = std::max(float(y), a.z), to = std::min(float(y + 1), b.z);
      const float d = (to - from) * sign;
      const float limit = float(width);
      float x0 = std::clamp(a.x + (from - a.z) * slope, 0.f, limit);
      float x1 = std::clamp(a.x + (to - a.z) * slope, 0.f, limit);
      if (x0 > x1)
        std::swap(x0, x1);
      float* row = area.data() + size_t(y) * size_t(stride);
      const int i = int(x0), last_ = int(std::ceil(x1));
      if (last_ <= i + 1) {
        const float middle = (x0 + x1) * .5f - float(i);
        row[i] += d * (1 - middle);
        row[i + 1] += d * middle;
        continue;
      }
      // The edge crosses several pixels of this row.
      const float s = 1 / (x1 - x0);
      float before = 0;
      for (int x = i; x < last_; ++x) {
        const float l = std::max(x0, float(x)), r = std::min(x1, float(x + 1));
        // Area to the right of the edge inside this pixel.
        const float share = (r - l) * s;
        const float covered = share * (float(x + 1) - (l + r) * .5f);
        row[x] += d * (covered + before);
        row[x + 1] += d * (share - covered);
        before = 0;
      }
    }
  }
  for (int y = 0; y < height; ++y) {
    const int py = y + top;
    float sum = 0;
    for (int x = 0; x < width; ++x) {
      sum += area[size_t(y) * size_t(stride) + size_t(x)];
      const int px = x + left;
      if (py < 0 || py >= picture.height || px < 0 || px >= picture.width)
        continue;
      const float cover = std::min(1.f, std::abs(sum));
      auto& pixel = picture.pixels[size_t(py) * size_t(picture.width) + size_t(px)];
      const float old = float(pixel) / 255.f;
      pixel = uint8_t(std::lround(255.f * (cut ? old * (1 - cover) : old + (1 - old) * cover)));
    }
  }
}
}  // namespace battle
