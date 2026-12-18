#include "combat_pose.hpp"
namespace battle::people {
namespace {
using Key = WeaponPose;
Key operator+(Key a, Key b) { return {a.hand + b.hand, a.tilt + b.tilt, a.sweep + b.sweep, a.edge + b.edge}; }
Key operator*(Key a, float s) { return {a.hand * s, a.tilt * s, a.sweep * s, a.edge * s}; }
Key blend(Key a, Key b, float t) { return a * (1 - t) + b * t; }
Key hermite(Key a, Key b, Key va, Key vb, float t) {
  // Continuous angular and linear velocity through the contact key.
  return blend(a, b, ease(t)) + va * (t * (1 - t) * (1 - t)) + vb * (t * t * (t - 1));
}
} // namespace
WeaponPose swingPose(Strike strike, bool axe, float phase, float stride, float run, float breath, float style,
                     float bounce, bool checked) {
  const Key ready = {{-.348f, .959f + .076f * style + bounce, .28f + .17f * stride + .008f * breath},
                     (axe ? .676f : .94f) + .12f * style + .095f * stride + .012f * breath,
                     .113f - .23f * run,
                     -pi * .5f};
  if (phase >= 1 || phase <= 0)
    return ready;
  Key load, hit, follow, stop;
  float wind = .31f, end = .765f;
  if (axe) {
    // The haft is shorter than a sword. Lead with the beard, then pull
    // the head down and clear instead of carrying a point through a thrust.
    bool back = strike == Strike::left;
    wind = .348f;
    end = .734f;
    load = back ? Key{{.052f, 1.54f, .477f}, .34f, .64f, -2.34f}
                : Key{{-.499f, 1.627f, .105f}, -.54f, .47f, -1.09f};
    hit = {{-.116f, 1.263f, .72f}, 1.37f, back ? .086f : -.032f, back ? -2.31f : -.898f};
    follow = {{back ? -.443f : .104f, .912f, .53f}, 2.13f, back ? -.44f : .41f, -1.57f};
    stop = {{-.359f, 1.382f, .419f}, .788f, -.137f, -1.31f};
  } else if (strike == Strike::thrust) {
    wind = .313f;
    end = .717f;
    load = {{-.366f, 1.179f, .131f}, 1.397f, .26f, -1.40f};
    hit = {{-.087f, 1.31f, .832f}, 1.567f, .084f, -1.35f};
    follow = {{-.148f, 1.249f, .692f}, 1.637f, .114f, -1.39f};
    stop = {{-.427f, 1.257f, .388f}, 1.041f, -.26f, -1.154f};
  } else if (strike == Strike::overhead) {
    wind = .34f;
    load = {{-.305f, 1.865f, .101f}, -.832f, .036f, -1.57f};
    hit = {{-.148f, 1.435f, .696f}, 1.673f, .146f, -1.57f};
    follow = {{-.225f, .914f, .551f}, 2.327f, .091f, -1.57f};
    stop = {{-.28f, 1.569f, .347f}, .69f, -.065f, -1.57f};
  } else if (strike == Strike::left) {
    // Clear the shield on the high side before unwinding to the right.
    load = {{.038f, 1.519f, .541f}, .862f, .866f, -2.91f};
    hit = {{-.126f, 1.317f, .711f}, 1.566f, .071f, -2.94f};
    follow = {{-.614f, 1.026f, .342f}, 1.973f, -.977f, -2.651f};
    stop = {{-.248f, 1.371f, .451f}, .951f, .51f, -2.515f};
  } else {
    load = {{-.617f, 1.485f, .098f}, .821f, -1.14f, -.48f};
    hit = {{-.139f, 1.31f, .743f}, 1.611f, .114f, -.25f};
    follow = {{.104f, 1.081f, .552f}, 1.94f, .976f, -.449f};
    stop = {{-.439f, 1.413f, .391f}, .98f, -.51f, -.73f};
  }
  if (phase < wind)
    return blend(ready, load, ease(phase / wind));
  const Key velocity = (follow + load * (-1)) * (1.12f / (end - wind));
  if (phase < contact)
    return hermite(load, hit, {}, velocity * (contact - wind), (phase - wind) / (contact - wind));
  if (checked) {
    follow = stop;
    end = .746f;
  }
  if (phase < end)
    return hermite(hit, follow, velocity * ((end - contact) * (checked ? .16f : 1)), {},
                   (phase - contact) / (end - contact));
  return blend(follow, ready, ease((phase - end) / (1 - end)));
}

DrawPose drawPose(float phase, float bounce, float stride) {
  // Raise to the sight line, draw with the back, settle at the cheek,
  // then let the draw hand follow the string backwards after release.
  float open = ease(phase / .305f) - ease((phase - .736f) / .264f);
  float anchor = ease((phase - .161f) / .298f) - ease((phase - .673f) / .301f);
  float release = wave(phase, contact, .661f, .93f);
  V bow = {.18f - .274f * open - .025f * anchor, 1.023f + bounce + .456f * open,
           .456f + .234f * open + .086f * anchor - .078f * stride};
  V nock = bow + V{-.049f - .016f * anchor, .038f * anchor, -.201f - .464f * anchor};
  nock = nock + V{-.087f, .014f, -.098f} * release;
  nock = nock + V{-.102f, -.083f, .061f} * wave(phase, .701f, .83f, .987f);
  return {bow, nock, open, anchor, release};
}
} // namespace battle::people
