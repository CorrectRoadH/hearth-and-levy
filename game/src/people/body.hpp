#pragma once
#include <algorithm>
#include <cmath>
namespace battle {
struct V {
  float x = 0, y = 0, z = 0;
  V operator+(V v) const { return {x + v.x, y + v.y, z + v.z}; }
  V operator-(V v) const { return {x - v.x, y - v.y, z - v.z}; }
  V operator*(float f) const { return {x * f, y * f, z * f}; }
  float dot(V v) const { return x * v.x + y * v.y + z * v.z; }
  V cross(V v) const { return {y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x}; }
  V unit() const { return *this * (1 / std::sqrt(std::max(1.e-12f, dot(*this)))); }
};
struct Basis {
  V x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, p{};
  V dir(V v) const { return x * v.x + y * v.y + z * v.z; }
  V at(V v) const { return p + dir(v); }
  Basis operator*(Basis b) const { return {dir(b.x), dir(b.y), dir(b.z), at(b.p)}; }
};
inline Basis shift(V p) {
  Basis b;
  b.p = p;
  return b;
}
inline Basis pitch(float t) {
  float c = std::cos(t), s = std::sin(t);
  return {{1, 0, 0}, {0, c, s}, {0, -s, c}};
}
inline Basis yaw(float t) {
  float c = std::cos(t), s = std::sin(t);
  return {{c, 0, -s}, {0, 1, 0}, {s, 0, c}};
}
inline Basis roll(float t) {
  float c = std::cos(t), s = std::sin(t);
  return {{c, s, 0}, {-s, c, 0}, {0, 0, 1}};
}
inline Basis readPose(const float* b) {
  return {{b[0], b[4], b[8]}, {b[1], b[5], b[9]}, {b[2], b[6], b[10]}, {b[3], b[7], b[11]}};
}
inline void writePose(float* b, Basis m) {
  b[0] = m.x.x;
  b[1] = m.y.x;
  b[2] = m.z.x;
  b[3] = m.p.x;
  b[4] = m.x.y;
  b[5] = m.y.y;
  b[6] = m.z.y;
  b[7] = m.p.y;
  b[8] = m.x.z;
  b[9] = m.y.z;
  b[10] = m.z.z;
  b[11] = m.p.z;
}
inline Basis scaled(Basis b, float x, float y, float z) {
  b.x = b.x * x;
  b.y = b.y * y;
  b.z = b.z * z;
  return b;
}
} // namespace battle
