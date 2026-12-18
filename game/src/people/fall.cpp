#include "fall.hpp"
#include "field.hpp"

namespace battle::people {
namespace {
float ramp(float t, float a, float b) { return ease((t - a) / (b - a)); }
float drop(float t, float a, float b) {
  float x = std::clamp((t - a) / (b - a), 0.f, 1.f);
  return x * x;
}
float rebound(float t, float hit, float span) {
  float x = std::clamp((t - hit) / span, 0.f, 1.f);
  return 4 * x * (1 - x);
}
V mix(V a, V b, float x) { return a + (b - a) * x; }
} // namespace
// Intersect the two-bone solution circle with the ground plane. Moving
// the hinge straight up would shorten the shin or forearm at impact.
V groundBend(V a, V b, V joint, float bed, float side) {
  if (joint.y >= bed)
    return joint;
  V mid = (a + b) * .5f, axis = (b - a).unit(), radial = joint - mid;
  V across = V{0, 1, 0}.cross(axis).unit();
  V up = axis.cross(across);
  if (up.y < .001f)
    return joint;
  float h = (bed - mid.y) / up.y;
  float d = std::sqrt(std::max(0.f, radial.dot(radial) - h * h));
  float choose = radial.dot(across);
  return mid + up * h + across * (d * std::copysign(1.f, std::abs(choose) > .0001f ? choose : side));
}

// Separate angular travel from the forearm. Use rotations throughout to keep
// the blade rigid even if the item turns halfway around before ground contact.
Basis dropGear(Basis held, V impulse, bool shield, float time, float heading) {
  V velocity = impulse * (shield ? .54f : .66f);
  velocity.y = shield ? .72f : 1.14f;
  float base = shield ? .066f : .038f;
  float h = held.p.y - heightAt(held.p.x, held.p.z) - base;
  auto flight = [&](float height) {
    return (velocity.y + std::sqrt(velocity.y * velocity.y + 19.62f * std::max(.001f, height))) / 9.81f;
  };
  float hit = flight(h);
  V end = held.p + velocity * hit;
  hit = flight(held.p.y - heightAt(end.x, end.z) - base);
  float after = std::max(0.f, time - hit);
  float travel = std::min(time, hit) + .103f * (1 - std::exp(-9 * after));
  V centre = held.p + velocity * travel;
  float size = std::sqrt(held.x.dot(held.x));
  float bank = std::atan2(held.x.y, held.y.y);
  float azimuth = std::atan2(held.z.x, held.z.z);
  float angle = std::asin(std::clamp(-held.z.y / size, -1.f, 1.f));
  float settle = ramp(time, 0, hit + .031f);
  float bounce = rebound(time, hit, .145f);
  float drift = wrap(heading + (shield ? .69f : -1.43f) - azimuth);
  Basis b = yaw(azimuth + drift * (settle + .071f * bounce)) *
            pitch(std::lerp(angle, shield ? -pi * .5f : pi * .5f, settle) - .051f * bounce) *
            roll(bank * (1 - settle));
  float radius = shield ? .43f * std::abs(b.y.y) + .284f * std::abs(b.x.y)
                        : std::max({.94f * -b.y.y, .166f * b.y.y, .14f * std::abs(b.x.y)});
  float floor = heightAt(centre.x, centre.z);
  centre.y = std::max(floor + base + radius * size, held.p.y + velocity.y * time - 4.905f * time * time) +
             .033f * bounce - .95f * ease((time - 20) / 2);
  b.p = centre;
  return scaled(b, size, size, size);
}
FallPose::FallPose(const Motion &u, float time, float heading, int id) {
  if (time <= 0)
    return;
  V force = yaw(-heading).dir({u.impact.x, 0, u.impact.z});
  float variation = random(id + 782);
  leg = u.severed == 4 || u.severed == 7;
  side = u.severed                  ? (u.severed == 4 || u.severed == 10 ? 1.f : -1.f)
         : std::abs(force.x) > .09f ? (force.x > 0 ? 1.f : -1.f)
         : variation > .5f          ? 1.f
                                    : -1.f;
  forward = force.z > .18f || (u.severed && leg && force.z > -.64f);
  float lateral = std::clamp(std::abs(force.x), 0.f, 1.f);
  spread = .15f + .13f * variation + .28f * lateral + (leg ? .08f : 0);
  t = time * (.94f + .13f * random(id + 231) + (leg ? .14f : 0));
  // Breach of balance, hip impact, then the ribcage catches up.
  float shock = wave(t, 0, .118f, .386f);
  if (forward) {
    weight = drop(t, .092f, .423f) * .52f + drop(t, .479f, .806f) * .48f;
    spine = .202f * ramp(t, 0, .43f) + .798f * drop(t, .417f, .835f);
    slide = ramp(t, .061f, .914f);
    tilt = .216f * shock + 1.55f * spine - .104f * rebound(t, .835f, .146f);
  } else {
    weight = .17f * ramp(t, .06f, .355f) + .83f * drop(t, .226f, .615f);
    spine = .20f * ramp(t, .18f, .557f) + .80f * drop(t, .478f, .831f);
    slide = ramp(t, .083f, .784f);
    tilt = -.225f * shock + .184f * wave(t, .183f, .438f, .633f) - 1.565f * spine +
           .116f * rebound(t, .831f, .15f);
  }
  turn = (forward ? 1 : -1) * side * (.131f + .39f * lateral) * ramp(t, .082f, .768f);
  twist = side * (.209f * shock + (.29f + .48f * lateral) * wave(t, .137f, .568f, 1.045f) + .154f * spine);
}
V FallPose::pelvis(V p) const {
  float rise = forward ? .026f * rebound(t, .423f, .106f) + .017f * rebound(t, .806f, .126f)
                       : .039f * rebound(t, .615f, .142f) + .008f * rebound(t, .757f, .086f);
  return {p.x * (1 - slide) + side * spread * slide, p.y + (.152f - p.y) * weight + rise,
          p.z * (1 - slide) + (forward ? .618f : -.441f) * slide};
}
Basis FallPose::trunk(V p, float heading, float lean, float bank, bool upper) const {
  float free = 1 - ramp(t, .015f, .511f);
  float angle = upper ? tilt : (forward ? 1.f : -1.f) * 1.41f * ramp(t, .18f, .807f);
  float bend = -side * (leg ? .43f : .23f) * wave(t, .018f, .38f, .812f);
  return shift(p) * yaw(turn) * roll(bank * free + bend * (upper ? 1.f : .58f)) * pitch(lean * free + angle) *
         yaw(heading * free + twist * (upper ? 1.f : .53f));
}
Basis FallPose::head(Basis chest, Basis initial) const {
  float amount = ramp(t, 0, .193f);
  float nod =
      (forward ? -1.f : 1.f) * (.36f * wave(t, 0, .178f, .476f) + .23f * wave(t, .432f, .785f, .894f) -
                                .076f * wave(t, .872f, .937f, 1.047f));
  auto b = chest * yaw(side * ((forward ? 1.03f : .55f) * ramp(t, .374f, .977f))) * pitch(nod);
  b.p = chest.at({0, .661f, .015f});
  b.p.y = std::max(b.p.y, .146f + .024f * rebound(t, .88f, .118f));
  b.y = mix(initial.y, b.y, amount).unit();
  b.z = mix(initial.x, b.x, amount).cross(b.y).unit();
  b.x = b.y.cross(b.z);
  return b;
}
V FallPose::ankle(int k, V foot, V hip) const {
  float s = k ? -1.f : 1.f;
  bool weak = side == s;
  float start = forward ? .115f : (weak ? .308f : .423f);
  float release = ramp(t, start, weak ? .904f : 1.054f);
  V target = V{side * spread, .099f, forward ? .618f : -.441f} +
             yaw(turn).dir({s * (weak ? .415f : .217f), 0, (forward ? -1.f : 1.f) * (weak ? .565f : .813f)});
  V a = mix(foot, target, release);
  a.y += wave(t, start, start + .204f, start + .454f) * (forward ? .115f : weak ? .073f : .029f);
  V delta = a - hip;
  if (delta.dot(delta) > .852f * .852f)
    a = hip + delta.unit() * .852f;
  return a;
}
V FallPose::palm(int k, V original, V shoulder) const {
  float s = k ? -1.f : 1.f;
  float lead = side == s ? 0 : .083f;
  float reach = ramp(t, .043f + lead, .557f + lead);
  float brace = wave(t, .264f, .603f, .945f);
  V local = {s * (.399f + .115f * brace), -.233f - .149f * brace,
             forward ? .264f + .159f * brace : .227f - .424f * brace};
  V wrist = shoulder + yaw(turn).dir(local);
  float landed = ramp(t, .447f + lead, .814f + lead);
  const float touch = forward ? .707f + lead : .758f + lead;
  V rest = V{side * spread, .087f, forward ? .618f : -.441f} +
           yaw(turn).dir({s * (k ? .657f : .702f), 0, (forward ? 1.f : -1.f) * (s == side ? .64f : .224f)});
  wrist = mix(wrist, rest, landed);
  wrist.y = std::max(wrist.y, .087f + .029f * rebound(t, touch, .162f));
  return mix(original, wrist, reach) + V{s * .08f, .096f, -.083f} * wave(t, .012f, .192f, .438f);
}
Basis FallPose::gear(int k, Basis held, V hand) const {
  // Let the shield roll onto its rim. Release the blade along the wrist's
  // outgoing arc, then dissipate the last slide against the ground.
  float amount = ramp(t, .086f, k ? .693f : .785f);
  float contactTime = k ? .693f : .785f;
  float bounce = rebound(t, contactTime, .148f);
  float slideOut = ramp(t, .346f, .972f);
  Basis flat = yaw(turn + (k ? -2.08f : .364f)) * pitch(k ? 1.571f : -1.571f);
  Basis b;
  b.y = mix(held.y, flat.y, amount).unit();
  b.z = mix(held.z, flat.z, amount).unit();
  b.x = b.y.cross(b.z).unit();
  b.z = b.x.cross(b.y);
  b.p = hand;
  if (k) {
    b.p.x -= .176f * slideOut;
    b.p.y = std::lerp(hand.y, .038f, ramp(t, .281f, .693f)) + .036f * bounce;
    b.p.y = std::max(b.p.y, .018f + std::abs(b.x.y) * .14f + std::max(.17f * b.y.y, -.945f * b.y.y));
  } else {
    b.p.y = std::max(hand.y, .066f + .29f * std::abs(b.x.y) + .429f * std::abs(b.y.y) + .026f * bounce);
  }
  return b;
}
} // namespace battle::people
