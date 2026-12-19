#include "rowing.hpp"
#include "kinematics.hpp"

namespace battle::people {
Rowing Rowing::stroke(float phase, bool moving) {
  phase -= std::floor(phase);
  const float breath = std::sin(phase * 2 * pi);
  if (!moving)
    return {.324f, .102f, .087f, .105f + .013f * breath, .12f + .055f * breath};
  // Set the blades at the catch. Pull for the first 43% of the cycle,
  // lift and feather on the slower recovery. Ease across the wrap.
  const float drive = ease(phase / .43f) - ease((phase - .43f) / .57f);
  const float wet = 1.f - ease((phase - .354f) / .126f) + ease((phase - .91f) / .09f);
  const float square = 1.f - ease((phase - .388f) / .146f) + ease((phase - .823f) / .126f);
  const float swing = ease(phase / .35f) - ease((phase - .49f) / .51f);
  return {-.46f + .927f * drive, .028f + .318f * wet, .109f + 1.2f * square,
          .405f - .572f * swing, .031f * breath};
}

Basis Rowing::oar(int side) const {
  // The sculpted shaft falls 14 cm per metre. Feather about the shaft,
  // keeping the centre of the wrapped handle and thole exactly in line.
  const float axis = side * std::atan(.14f);
  const Basis spin = roll(-axis) * pitch(side * feather) * roll(axis);
  return shift({side * .72f, .47f, -.12f}) * yaw(side * sweep) * roll(-side * depth) * spin;
}

void Rowing::animate(const Motion &u, iso_crowd_instance &out, Basis hull) const {
  using enum Joint;
  out = {};
  out.seed = u.seed;
  out.weather_amount = (1.f - .01f * u.hp) * .89f;
  out.weather_colour[0] = .137f;
  out.weather_colour[1] = .0027f;
  out.weather_colour[2] = .003f;
  const float size = u.scale();
  const auto root = scaled(hull * shift(seat) * yaw(pi), size, size, size);
  auto set = [&](Joint joint, Basis frame) { writePose(out.joints[unsigned(joint)], root * frame); };
  const Basis waist = shift({0, .114f, 0}) * pitch(.26f * lean);
  const Basis chest = shift(waist.p) * pitch(lean);
  set(Hips, waist);
  set(Torso, chest);
  set(Head, shift(chest.at({0, .661f, .015f})) * yaw(look) * pitch(.116f + lean * .18f));
  set(Mantle, shift(chest.at({0, .474f, -.127f})) * pitch(std::max(0.f, lean)));
  for (int side : {-1, 1}) {
    const bool left = side < 0;
    const float sign = -float(side);
    // The body faces the stern. Solve for height above the deck and the
    // exact handle positions independently of an individual's stature.
    V hip = waist.at({sign * .099f, 0, 0});
    V boot = {sign * .148f, .105f - (seat.y - .064f) / size, .683f};
    V knee = bend(hip, boot, {sign * .079f, 1, .3f}, .425f);
    set(left ? LeftThigh : RightThigh, limb(hip, knee, .435f));
    set(left ? LeftShin : RightShin, limb(knee, boot, .415f));
    set(left ? LeftFoot : RightFoot, shift(boot) * yaw(sign * .126f));

    const Basis pin = oar(side);
    const V hand = yaw(pi).dir(pin.at({-side * .55f, .077f, 0}) - seat) * (1.f / size);
    const V shoulder = chest.at({sign * .204f, .443f, 0});
    const V elbow = bend(shoulder, hand, {sign * .89f, -.61f, -1.f}, .34f);
    Basis fore = limb(elbow, hand, .34f);
    const V shaft = yaw(pi).dir(pin.dir({1, -side * .14f, 0})).unit();
    fore = fore * yaw(std::atan2(shaft.dot(fore.x), std::max(.21f, shaft.dot(fore.z))));
    set(left ? LeftArm : RightArm, limb(shoulder, elbow, .34f));
    set(left ? LeftForearm : RightForearm, fore);
  }
}
} // namespace battle::people
