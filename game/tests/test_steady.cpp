// The rules have to come out the same on every system, down to the last digit. Otherwise a saved town
// could not be played back on another computer, or after an update of its C library.
#include "steady.hpp"
#include <algorithm>
#include <bit>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace battle;
void require(bool good, const char* what) {
  if (!good)
    throw std::runtime_error(what);
}
struct Sum {
  uint64_t value = 14695981039346656037ull;
  double worst = 0;
  void add(float got, double exact) {
    value = (value ^ std::bit_cast<uint32_t>(got)) * 1099511628211ull;
    worst = std::max(worst, std::abs(got - exact) / std::max(std::abs(exact), 1e-3));
  }
};
}  // namespace

int main() try {
  uint32_t state = 5;
  const auto roll = [&](float span) {
    state = state * 1664525u + 1013904223u;
    return (float(state >> 8) * (1.f / 16777216) - .5f) * span;
  };
  Sum sines, cosines, tangents, angles, lengths;
  for (int i = 0; i < 300000; ++i) {
    const float turn = roll(i % 3 ? 12.f : 8000.f), y = roll(i % 5 ? 3.f : 400.f), x = roll(i % 7 ? 3.f : 400.f), look = roll(2.8f);
    sines.add(steady::sin(turn), std::sin(double(turn)));
    cosines.add(steady::cos(turn), std::cos(double(turn)));
    tangents.add(steady::tan(look), std::tan(double(look)));
    angles.add(steady::atan2(y, x), std::atan2(double(y), double(x)));
    lengths.add(steady::hypot(y, x), std::hypot(double(y), double(x)));
  }
  for (const Sum* sum : {&sines, &cosines, &tangents, &angles, &lengths})
    require(sum->worst < 1.2e-7, "An angle is not exact enough");
  for (float y : {0.f, -0.f})
    for (float x : {0.f, -0.f, 1.f, -1.f})
      require(steady::atan2(y, x) == std::atan2(y, x), "An angle points the wrong way along an axis");
  std::printf("%016llx %016llx %016llx %016llx %016llx\n", (unsigned long long)sines.value, (unsigned long long)cosines.value,
              (unsigned long long)tangents.value, (unsigned long long)angles.value, (unsigned long long)lengths.value);
  require(sines.value == 0x67bccaaf8acb1ee4 && cosines.value == 0x94e4c50ada27a4da && tangents.value == 0xeeaf9a2a1d9f0bd8 &&
              angles.value == 0xd460ea9ea6126bfc && lengths.value == 0x73acd29873950c7e,
          "This compiler rounds differently. Saved towns would not play back on other systems");
  std::puts("Steady angles passed");
} catch (const std::exception& error) {
  std::fprintf(stderr, "%s\n", error.what());
  return 1;
}
