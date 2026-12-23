#pragma once
#include <cmath>
#include <cstdint>
#include <numbers>

// Angles for the rules of the game. The C library of every system rounds a sine in its own way, and an update
// may change that. A saved town would then no longer play back to the state in which it was saved. These use
// only operations that round the same way everywhere. They are exact enough for a float.
namespace battle::steady {
struct Turn {
  double sine, cosine;
};
inline Turn turn(double angle) {
  constexpr double quarter = std::numbers::pi / 2, each = 2 / std::numbers::pi;
  const double quarters = std::floor(angle * each + .5);
  const double x = angle - quarters * quarter, s = x * x;
  constexpr double s3 = -1. / 6, s5 = 1. / 120, s7 = -1. / 5040, s9 = 1. / 362880, s11 = -1. / 39916800;
  constexpr double c2 = -1. / 2, c4 = 1. / 24, c6 = -1. / 720, c8 = 1. / 40320, c10 = -1. / 3628800;
  const double sine = x + x * s * (s3 + s * (s5 + s * (s7 + s * (s9 + s * s11))));
  const double cosine = 1 + s * (c2 + s * (c4 + s * (c6 + s * (c8 + s * c10))));
  switch (int64_t(quarters) & 3) {
    case 0: return {sine, cosine};
    case 1: return {cosine, -sine};
    case 2: return {-sine, -cosine};
    default: return {-cosine, sine};
  }
}
inline float sin(float angle) { return float(turn(angle).sine); }
inline float cos(float angle) { return float(turn(angle).cosine); }
inline float tan(float angle) {
  const auto [sine, cosine] = turn(angle);
  return float(sine / cosine);
}
// The angle of a point, from the x axis towards the y axis.
inline float atan2(float y, float x) {
  constexpr double pi = std::numbers::pi, bend = .41421356237309503;  // the tangent of an eighth of a half turn
  const double wide = std::abs(double(x)), high = std::abs(double(y)), longer = wide > high ? wide : high;
  double angle = 0;
  if (longer > 0) {
    double t = (wide > high ? high : wide) / longer;
    if (t > bend) {
      t = (t - 1) / (t + 1);
      angle = pi / 4;
    }
    const double s = t * t;
    double sum = 0;
    for (int n = 23; n > 0; n -= 2)
      sum = 1. / n - s * sum;
    angle += t * sum;
    if (high > wide)
      angle = pi / 2 - angle;
  }
  if (std::signbit(x))
    angle = pi - angle;
  return float(std::copysign(angle, double(y)));
}
inline double hypot(double a, double b) { return std::sqrt(a * a + b * b); }
inline float hypot(float a, float b) { return float(std::sqrt(double(a) * a + double(b) * b)); }
}  // namespace battle::steady
