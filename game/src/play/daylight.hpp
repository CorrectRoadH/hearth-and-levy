#pragma once
#include "assets.hpp"

namespace battle::rts {
// Both cameras share the host's clock. Keep the submitted light storage alive
// until iso_render has returned, including when a camera changes this frame.
class Daylight {
public:
  void apply(iso_frame &frame, const Assets &art, int tick);

private:
  std::array<iso_lantern, ISO_MAX_LAMPS> lamps{};
};
} // namespace battle::rts
