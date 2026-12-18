#pragma once
#include "battle.hpp"
#include "field.hpp"
#include <string>
namespace battle {
struct Screen {
  int w = 1600, h = 900;
  iso_camera cam{{0, 0, 0}, 0, 48};
  Point project(Point p, float y = 0) const {
    float c = std::cos(cam.heading * pi / 4), s = std::sin(cam.heading * pi / 4);
    float x = p.x - float(cam.target[0]), z = p.z - float(cam.target[2]), scale = h / cam.view_height;
    return {w * .5f + (c * x - s * z) * scale,
            h * .5f + (.57735027f * (s * x + c * z) - .81649658f * (y - float(cam.target[1]))) * scale};
  }
};
struct Controls {
  bool dragging = false, paused = false, show = true, attack = false, fullscreen = false;
  float speed = 1, fps = 0, gpu = 0, flash = 0;
  Point down, mouse, mark;
  std::string message;
};
class Hud {
 public:
  Hud();
  iso_overlay draw(const Battle& sim, const Screen& screen, const Controls& ui);

 private:
  static constexpr int width = 1024, height = 256;
  struct Glyph {
    int x, y, width, height;
  };
  Glyph chars[3][128]{};
  std::vector<uint8_t> coverage;
  std::vector<iso_sprite> sprites;
  void rect(float x, float y, float w, float h, uint32_t rgb, float alpha = 1);
  void text(float x, float y, const std::string& label, uint32_t rgb, int font = 0, bool center = false);
  void outline(float x, float y, float w, float h, uint32_t rgb, float alpha);
};
}  // namespace battle
