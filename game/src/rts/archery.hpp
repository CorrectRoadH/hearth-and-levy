#pragma once
#include "world.hpp"

namespace battle::rts {
// Local coordinates of the woven targets in tools/art/settlement/defence.py.
namespace practice {
constexpr float centre = 1.171f, spacing = 1.486f, radius = .579f, bull = .106f, face = -.90f;
enum class Contact { Miss, Cover, Straw, Bull };
Contact intersect(const Missile &, const Object &range, float begin, float &end);
} // namespace practice
} // namespace battle::rts
