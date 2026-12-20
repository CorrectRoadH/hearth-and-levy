#pragma once
#include "battle.hpp"
#include "field.hpp"
#include <memory>
#include <string>
#include <unordered_map>

namespace battle::platform { class GrayCanvas; }
namespace battle {
struct Screen {
  int w = 1600, h = 900;
  iso_camera cam{{0, 0, 0}, 0, 48};
  int subject=0;
  iso_perspective lens{};
  bool external=false;
  float lowerHands=0;
  float brace=0,dash=0;
  Point sway{};
  // Keep a full ring around the eye for cast shadows and short secondary
  // paths. Outside it, include the forward cone plus the object's bounds.
  bool inSight(Point p,float radius)const{
    const Point delta=p-Point{float(lens.eye[0]),float(lens.eye[2])};
    float margin=22.f+radius;
    if(delta.sq()<margin*margin)return true;
    Point forward{std::sin(lens.yaw),std::cos(lens.yaw)};
    float z=forward.x*delta.x+forward.z*delta.z;
    float x=forward.z*delta.x-forward.x*delta.z;
    return z>-radius&&std::abs(x)<std::max(0.f,z)*std::tan(.5f*lens.vertical_fov)*w/h+margin;
  }
  Point project(Point p) const { return project(p, heightAt(p.x, p.z)); }
  Point project(Point p, float y) const {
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
  ~Hud();
  Hud(const Hud&) = delete;
  Hud& operator=(const Hud&) = delete;
  iso_overlay draw(const Battle& sim, const Screen& screen, const Controls& ui);

 private:
  static constexpr int width = 1024, height = 1024;
  struct Glyph {
    int x, y, width, height;
  };
  Glyph chars[3][128]{};
  std::vector<uint8_t> coverage;
  std::vector<iso_sprite> sprites;
  std::unique_ptr<platform::GrayCanvas> raster;
  int dynStartY = 0, dynX = 0, dynY = 0, dynRowH = 0;
  std::unordered_map<uint64_t, Glyph> unicodeChars;
  Glyph glyphFor(int font, uint32_t cp);
  void rect(float x, float y, float w, float h, uint32_t rgb, float alpha = 1);
  void text(float x, float y, const std::string& label, uint32_t rgb, int font = 0, bool center = false);
  void outline(float x, float y, float w, float h, uint32_t rgb, float alpha);
};
}  // namespace battle
