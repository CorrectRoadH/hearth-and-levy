#pragma once
#include "ui/canvas.hpp"

namespace battle::rts {
// Covers the window until the land is ready.
class LoadingScreen {
 public:
  // The result stays valid until the next call.
  const iso_overlay* draw(const Screen& screen, float share);

 private:
  Canvas g{true};
  iso_overlay picture{};
  float shown = 0;
};
}  // namespace battle::rts
