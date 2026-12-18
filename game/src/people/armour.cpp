#include "armour.hpp"
#include "motion.hpp"
#include "body.hpp"

namespace battle {
namespace {
struct Paint {
  float r,g,b,m,rough=.58f;
  iso_finish finish=ISO_SMOOTH;
};
constexpr Paint steel{.39f,.40f,.415f,.93f,.335f,ISO_BRUSHED},
  edge{.62f,.635f,.65f,.96f,.245f,ISO_BRUSHED},iron{.173f,.183f,.195f,.91f,.397f,ISO_BRUSHED},
  blueSteel{.227f,.246f,.26f,.94f,.325f,ISO_BRUSHED},brass{.51f,.285f,.094f,.83f,.365f,ISO_BRUSHED},
  belt{.061f,.026f,.011f,0,.53f,ISO_HIDE},boots{.093f,.042f,.019f,0,.54f,ISO_HIDE},
  black{.007f,.007f,.008f,0,.83f},wool{1,1,1,-1,.85f,ISO_WOVEN},
  dark{.48f,.48f,.48f,-1,.83f,ISO_WOVEN},ivory{.51f,.417f,.278f,0,.84f,ISO_WOVEN},
  mail{.242f,.244f,.24f,.9f,.38f,ISO_LINKS},wood{.157f,.069f,.027f,0,.67f,ISO_GRAIN},
  paint{1,1,1,-1,.64f,ISO_PAINTED},chalk{.49f,.408f,.28f,0,.68f,ISO_PAINTED};
struct Ring {
  float h, w, d, z = 0;
};

class Armour {
  Mesh result;
  int n;
  uint32_t joint = 0;
  uint32_t vertex(V p, V normal, Paint colour) {
    result.vertices.push_back(
        {{p.x, p.y, p.z}, {normal.x, normal.y, normal.z}, {colour.r, colour.g, colour.b}, colour.m, joint,colour.rough,colour.finish});
    return uint32_t(result.vertices.size() - 1);
  }
  void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    result.indices.insert(result.indices.end(), {a, b, c, c, d, a});
  }
  void face(V a, V b, V c, V d, Paint colour) {
    V normal = (b - a).cross(c - a).unit();
    auto start = vertex(a, normal, colour);
    vertex(b, normal, colour);
    vertex(c, normal, colour);
    vertex(d, normal, colour);
    quad(start, start + 1, start + 2, start + 3);
  }
  void box(V p, V size, Paint colour, Basis axes = {}) {
    V x = axes.x * (size.x * .5f), y = axes.y * (size.y * .5f), z = axes.z * (size.z * .5f);
    for (int i = 0; i < 2; i++) {
      face(p - x - y + z, p + x - y + z, p + x + y + z, p - x + y + z, colour);
      face(p + x - y + z, p + x - y - z, p + x + y - z, p + x + y + z, colour);
      face(p - x + y + z, p + x + y + z, p + x + y - z, p - x + y - z, colour);
      x = x * (-1);
      y = y * (-1);
      z = z * (-1);
    }
  }
  void turn(std::initializer_list<Ring> profile, Paint mat, Basis base = {}, int sides = 0) {
    int count = sides ? sides : n;
    int row = 0;
    for (auto i = profile.begin(); i != profile.end(); ++i, ++row) {
      const auto& a = row ? i[-1] : *i;
      const auto& b = i + 1 != profile.end() ? i[1] : *i;
      uint32_t start = uint32_t(result.vertices.size());
      for (int k = 0; k < count; k++) {
        const float t = 2 * pi * k / count, s = std::sin(t), c = std::cos(t);
        const float tilt = (a.w - b.w) * s * s + (a.d - b.d) * c * c + (a.z - b.z) * c;
        V normal = {s * (b.h - a.h), tilt, c * (b.h - a.h) * i->w / std::max(.001f, i->d)};
        vertex(base.at({s * i->w, i->h, c * i->d + i->z}), base.dir(normal.unit()), mat);
        if (row) {
          auto first = start + k, second = start + (k + 1) % count;
          quad(first - count, second - count, second, first);
        }
      }
    }
  }
  void band(float h, float w, float d, float dy, Paint mat) { turn({{h, w, d}, {h + dy, w, d}}, mat); }
  #include "harness.inl"

  void standard() {
    joint = 15;
    turn({{-.54f, .021f, .021f}, {1.55f, .021f, .021f}}, belt, {}, 6);
    turn({{1.48f, .023f, .023f}, {1.6f, .08f, .08f}, {1.81f, .001f, .001f}}, brass, {}, 5);
    const auto flag = [](float t, float h) {
      return V{.11f * std::sin(t * 8.f + h * 1.6f) * t, 1.49f - .17f * t + h * .72f,
               -1.18f * t * (1.f - .27f * wave(h, -1, -.5f, 0))};
    };
    for (int i = 0; i < 8; i++) {
      float a = i / 8.f, b = (i + 1) / 8.f;
      const float rows[] = {-1.f, -.942f, -.553f, -.50f, -.447f, -.058f, 0.f};
      for (int j = 0; j < 6; j++) {
        float lo = rows[j], hi = rows[j + 1];
        face(flag(a, lo), flag(b, lo), flag(b, hi), flag(a, hi),
             j == 0 || j == 5   ? brass
             : j == 2 || j == 3 ? ivory
                                : wool);
      }
    }
  }

 public:
  Mesh make(int sides) {
    n = sides;
    harness();
    standard();
    // Wet, irregular droplets and wound caps are instanced separately by the path tracer.
    joint = 16;
    turn({{-1, .03f, .03f}, {-.32f, .86f, .88f}, {.17f, 1, 1}, {.65f, .67f, .7f}, {1, .04f, .04f}},
         {.195f, .002f, .003f, .09f}, {}, 7);
    joint = 17;
    turn({{-.1f, .01f, .01f}, {-.05f, 1, .84f}, {.18f, .83f, .97f}, {.4f, .03f, .03f}},
         {.167f, .003f, .004f, .06f}, {}, 11);
    return std::move(result);
  }
};

} // namespace
Mesh armourMesh(int sides) { return Armour().make(sides); }

} // namespace battle
