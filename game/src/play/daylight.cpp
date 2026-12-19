#include "daylight.hpp"
#include "people/motion.hpp"
#include "town/community.hpp"
#include <span>

namespace battle::rts {
void Daylight::apply(iso_frame &frame, const Assets &art, int tick) {
  frame.lamp_count = 0;
  frame.lamps = nullptr;
  if (tick < 0) {
    frame.sun_elevation = .666f;
    frame.sun_azimuth = -2.189f;
    return;
  }
  const float phase = float(tick % Community::day) / Community::day * 2 * pi;
  const float altitude = std::sin(phase);
  frame.sun_elevation = .47f + .36f * altitude - .47f * ease((.24f - altitude) / .48f);
  frame.sun_azimuth = -2.19f + .68f * std::cos(phase);
  const float strength = ease((.22f - frame.sun_elevation) / .23f);
  if (strength == 0 || !frame.crowd)
    return;

  // Only submitted walls can carry light. This keeps fog, building variants
  // and unfinished work sites consistent with the architecture pass.
  const auto *origin = frame.perspective ? frame.perspective->eye : frame.camera.target;
  const V eye{float(origin[0]), float(origin[1]), float(origin[2])};
  std::array<float, ISO_MAX_LAMPS> distances{};
  for (auto &piece : std::span(frame.crowd->pieces, frame.crowd->piece_count)) {
    for (auto local : art.lamps[piece.joint]) {
      const auto transform = readPose(piece.transform);
      const V p = transform.at(local);
      const V delta = p - eye;
      const float d2 = delta.dot(delta);
      auto slot = frame.lamp_count;
      if (slot == lamps.size()) {
        slot = uint32_t(std::max_element(distances.begin(), distances.end()) - distances.begin());
        if (d2 >= distances[slot])
          continue;
      } else
        ++frame.lamp_count;
      distances[slot] = d2;
      const float size = std::sqrt(std::max(
          {transform.x.dot(transform.x), transform.y.dot(transform.y), transform.z.dot(transform.z)}));
      lamps[slot] = {{p.x, p.y, p.z}, .199f * size, {3.4f * strength, 1.15f * strength, .285f * strength}};
    }
  }
  if (frame.lamp_count)
    frame.lamps = lamps.data();
}
} // namespace battle::rts
