#pragma once
#include <cmath>
namespace battle {
inline float heightAt(float x, float z) {
  return .24f * std::sin(x * .124f + z * .055f) + .18f * std::cos(z * .203f - x * .041f) +
         .045f * std::sin(x * .7f + z * .48f);
}
} // namespace battle
