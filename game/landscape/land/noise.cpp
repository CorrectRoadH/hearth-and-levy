#include "land/noise.hpp"

#include <limits>

namespace game {

constexpr double crease = 0.075;

double hash(int i, int j, int salt) {
  uint32_t h = uint32_t(i) * 374761393u ^ uint32_t(j) * 668265263u ^ uint32_t(salt) * 1274126177u;
  h = (h ^ h >> 13) * 1274126177u;
  h = (h ^ h >> 16) * 2246822519u;
  return (h ^ h >> 15) / 4294967296.0;
}

double noise(double x, double z, int salt) {
  const double i = std::floor(x), j = std::floor(z);
  const double u = x - i, v = z - j;
  const double su = u * u * u * (u * (6 * u - 15) + 10), sv = v * v * v * (v * (6 * v - 15) + 10);
  const int a = int(i), b = int(j);
  const double near = mix(hash(a, b, salt), hash(a + 1, b, salt), su);
  const double far = mix(hash(a, b + 1, salt), hash(a + 1, b + 1, salt), su);
  return mix(near, far, sv) * 2 - 1;
}

double hills(double x, double z, int octaves, int salt) {
  double sum = 0, total = 0, weight = 1;
  double u = 0.8 * x - 0.6 * z, v = 0.6 * x + 0.8 * z;
  for (int i = 0; i < octaves; i++, weight *= 0.5) {
    sum += weight * noise(u, v, salt + i);
    total += weight;
    const double turned = 1.6 * u - 1.2 * v;
    v = 1.2 * u + 1.6 * v;
    u = turned;
  }
  return sum / total;
}

Cell cellAt(double x, double z, int salt, double unevenness) {
  struct Middle {
    double x, z, distance;
    int a, b;
  };
  const int i = int(std::floor(x)), j = int(std::floor(z));
  std::array<Middle, 25> middles;
  size_t count = 0, own = 0;
  for (int b = j - 2; b <= j + 2; b++)
    for (int a = i - 2; a <= i + 2; a++) {
      const double mx = a + 0.5 + unevenness * (hash(a, b, salt) - 0.5);
      const double mz = b + 0.5 + unevenness * (hash(a, b, salt + 1) - 0.5);
      middles[count] = {mx, mz, std::hypot(mx - x, mz - z), a, b};
      if (middles[count].distance < middles[own].distance) own = count;
      count++;
    }
  const Middle& here = middles[own];
  double border = std::numeric_limits<double>::infinity(), sum = 0;
  const Middle* beyond = &here;
  for (const Middle& other : middles) {
    if (&other == &here) continue;
    const double apart = std::hypot(other.x - here.x, other.z - here.z);
    // Changes hands smoothly at a border.
    const double further = (other.distance * other.distance - here.distance * here.distance) / 2;
    sum += std::exp(-further / crease);
    if (further / apart < border) {
      border = further / apart;
      beyond = &other;
    }
  }
  return {border, -crease * std::log(sum), here.distance, hash(here.a, here.b, salt + 2),
          hash(here.a + beyond->a, here.b + beyond->b, salt + 3)};
}

double Random::operator()() {
  state_ += 0x6d2b79f5u;
  uint32_t t = (state_ ^ state_ >> 15) * (1 | state_);
  t = (t + (t ^ t >> 7) * (61 | t)) ^ t;
  return (t ^ t >> 14) / 4294967296.0;
}

}  // namespace game
