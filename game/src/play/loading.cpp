#include "loading.hpp"

namespace battle::rts {
using namespace ink;

const iso_overlay* LoadingScreen::draw(const Screen& screen, float share) {
  constexpr float wide = 380;
  g.begin(screen);
  const Box all{0, 0, g.width, g.height};
  g.rect(all, dark);
  g.fade(all, panel, .85f, true);
  const float x = g.width / 2, y = g.height / 2;
  g.crest({x, y - 112}, 176);
  g.text(x, y + 26, "Hearth & Levy", cream, Font::Title, Aln::Middle);
  // Several plants can finish at once. The bar glides there.
  shown += (share - shown) * (share < 1 ? .08f : 1.f);
  const Box bar{x - wide / 2, y + 84, wide, 4};
  g.rect(bar, blue, .9f);
  g.rect({bar.x, bar.y, bar.w * shown, bar.h}, gold);
  g.text(x, y + 114, share < 1 ? "Growing woods, meadows and fields" : "Laying out the land", muted, Font::Body, Aln::Middle);
  picture = g.finish();
  picture.covers = 1;
  return &picture;
}
}  // namespace battle::rts
