#include "army.hpp"
#include "people/character.hpp"
#include "people/body.hpp"
#include "field.hpp"
#include <execution>
namespace battle {
Army::Army() {
  models[0] = armourMesh(10);
  models[1] = armourMesh(22);
  models[2] = armourMesh(44);
}
iso_crowd Army::pose(const Battle& sim, const iso_camera& camera, int width, int height) {
  const float ppm = height / camera.view_height;
  const Mesh& m = models[ppm > 116 ? 2 : ppm > 42 ? 1 : 0];
  visible.clear();
  const float theta = camera.heading * pi / 4, c = std::cos(theta), s = std::sin(theta);
  for (int i = 0; i < int(sim.units.size()); i++) {
    const auto& u = sim.units[i];
    float x = u.p.x - float(camera.target[0]), z = u.p.z - float(camera.target[2]);
    if (u.death > 22.f || std::abs(x * c - z * s) > width * .5f / ppm + 8 ||
        std::abs(x * s + z * c) * .57735f > camera.view_height * .5f + 8)
      continue;
    visible.push_back(i);
  }
  poses.resize(visible.size());
  std::for_each(std::execution::par, poses.begin(), poses.end(), [&](iso_crowd_instance& pose) {
    int id = visible[&pose - poses.data()];
    animate(sim.units[id], pose, sim.alpha, sim.time(), id,people::Equipment::infantry(id).grip(people::Action::Ready));
    people::dressInfantry(pose,id);
  });
  pieces.clear();
  const auto add = [&](Basis frame, uint32_t type) {
    auto& part = pieces.emplace_back();
    part.joint = type;
    std::fill_n(part.tint, 3, 1.f);
    writePose(part.transform, frame);
  };
  if (samples) {
    for (const auto& w : sim.wounds) {
      float x = w.p.x - float(camera.target[0]), z = w.p.z - float(camera.target[2]);
      if (std::abs(x * c - z * s) > width * .5f / ppm + 5 ||
          std::abs(x * s + z * c) * .57735f > camera.view_height * .5f + 5)
        continue;
      const float age = (sim.ticks - w.tick + sim.alpha) * step;
      float ground = heightAt(w.p.x, w.p.z);
      auto spot = [&](Point p, float r, float angle, float elongate) {
        float h = heightAt(p.x, p.z);
        Basis m = shift({p.x, h + .014f, p.z}) * yaw(angle);
        m.x.y = (heightAt(p.x + .1f * m.x.x, p.z + .1f * m.x.z) - h) * 10;
        m.z.y = (heightAt(p.x + .1f * m.z.x, p.z + .1f * m.z.z) - h) * 10;
        add(scaled(m, r, .033f, r * elongate), 17);
      };
      if (w.fatal && age > .18f) {
        float r = (.21f + .17f * random(w.seed)) * ease((age - .18f) / 1.6f);
        if (r > .002f) {
          spot(w.p, r, random(w.seed) * 6, 1.45f);
          if (ppm > 25)
            for (int i = 0; i < 6; i++) {
              float a = random(w.seed + 202 + i) * 6.28f;
              spot(w.p + Point{std::cos(a), std::sin(a)} * (r * .92f), r * (.29f + random(w.seed + i) * .45f), a,
                   1.51f);
            }
        }
      }
      int droplets = ppm > 90 ? (w.fatal ? 63 : 27) : ppm > 29 ? (w.fatal ? 23 : 10) : 4;
      for (int i = 0; i < droplets; i++) {
        uint32_t seed = w.seed + i * 31;
        float t = age - random(seed) * .12f;
        if (t < 0) continue;
        const auto dir = w.direction.unit();
        Point v =
            dir * (.62f + 3.6f * random(seed + 1)) + Point{-dir.z, dir.x} * ((random(seed + 2) - .5f) * 3.24f);
        float vy = 3.3f * random(seed + 3) - 1.24f;
        float flight = (vy + std::sqrt(vy * vy + 19.62f * w.height)) / 9.81f;
        Point p = w.p + v * std::min(t, flight);
        float r = (.009f + .024f * random(seed + 4)) * (w.fatal ? 1.22f : .84f);
        if (t >= flight) {
          if (i < (ppm > 45 ? 10 : 2)) spot(p, r * (w.fatal ? 2.f : 1.24f), std::atan2(v.x, v.z), 1.26f);
        } else {
          V position{p.x, ground + w.height + vy * t - 4.905f * t * t, p.z};
          V direction = V{v.x, vy - 9.81f * t, v.z}.unit();
          V across = direction.cross({0, 1, 0}).unit();
          add(scaled({across, direction, across.cross(direction), position}, r * .58f, r * 1.92f, r * .58f), 16);
        }
      }
    }
  }
  return {sizeof(iso_crowd),
          m.vertices.data(),
          uint32_t(m.vertices.size()),
          m.indices.data(),
          uint32_t(m.indices.size()),
          poses.data(),
          uint32_t(poses.size()),
          samples,
          pieces.data(),
          uint32_t(pieces.size()),sizeof(iso_crowd_vertex),uint64_t((&m-models.data())+1)};
}
}  // namespace battle
