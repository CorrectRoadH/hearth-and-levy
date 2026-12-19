#include "combat_pose.hpp"
namespace battle::people {
SpearPose thrustPose(float phase,float bounce,float stride,float guard,bool eye){
  const float level=ease(phase/.304f)-ease((phase-.742f)/.258f);
  const float jab=ease((phase-.318f)/.262f)-ease((phase-.614f)/.288f);
  const float windup=wave(phase,0,.302f,.555f);
  const float tilt=(eye?1.32f:1.16f)+level*(eye?.118f:.352f)-.159f*guard+.034f*stride;
  const float sweep=(eye?.47f:.661f)-jab*(eye?.357f:.554f)-.113f*windup+guard*.59f;
  V rear=eye?V{-.261f+.132f*jab,-.334f+.137f*level+.09f*guard,.114f+.207f*jab-.048f*windup}:
             V{-.281f+.148f*jab,1.057f+.174f*level+.129f*guard,.081f+.388f*jab-.145f*windup};
  rear.y+=bounce;
  rear.z+=.022f*stride;
  const float spacing=eye?.392f-.162f*jab:.514f-.208f*jab;
  return {rear,rear+(yaw(sweep)*pitch(tilt)).y*spacing,tilt,sweep};
}
namespace {
using Key = WeaponPose;
Key operator+(Key a, Key b) {
  return {a.hand + b.hand, a.tilt + b.tilt, a.sweep + b.sweep, a.edge + b.edge};
}
Key operator*(Key a, float s) {
  return {a.hand * s, a.tilt * s, a.sweep * s, a.edge * s};
}
Key blend(Key a, Key b, float t) {
  return a * (1 - t) + b * t;
}
Key hermite(Key a, Key b, Key va, Key vb, float t) {
  // Continuous angular and linear velocity through the contact key.
  return blend(a, b, ease(t)) + va * (t * (1 - t) * (1 - t)) + vb * (t * t * (t - 1));
}
Key arc(Key ready, Key load, Key hit, Key follow, Key stop, float wind, float end, float phase,
        bool checked) {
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
// Depth of the blade or axe head in the wielder's frame. These envelopes
// follow the dimensions of the steel in harness.inl, including the poll.
// The pommel matters at the top of a descending cut.
float weaponFront(const WeaponPose &s, bool axe) {
  auto orientation = yaw(s.sweep) * pitch(s.tilt) * yaw(s.edge);
  const float x = orientation.x.z, y = orientation.y.z, z = std::abs(orientation.z.z);
  if (!axe)
    return std::max({.941f * y + .009f, .089f * y + .159f * std::abs(x) + .025f * z, -.15f * y + .036f});
  return .005f + std::max({.748f * y + .025f, .596f * y + .041f, -.208f * y + .02f,
                           -.082f * x + .64f * y + .034f * std::abs(y) + .027f * z,
                           .188f * x + .617f * y + .134f * std::abs(y) + .025f * z,
                           .017f * x + .646f * y + .044f * std::abs(y) + .025f * z});
}

} // namespace

// At close range turn the cut across the guard, then fold the elbow by
// any remaining excess before the two-bone solve. The hand, grip and
// cutting edge move as a unit. Never scale a blade to fit a short reach.
WeaponPose closeCut(WeaponPose key, Strike strike, bool axe, float phase, float room, bool checked) {
  const float reach = axe ? 1.46f : 1.69f;
  if (room >= reach + .08f)
    return key;
  const bool jab = strike == Strike::thrust && !axe;
  // Keep the fist outside the chest and let the tip pass across the
  // guard. As room opens up, blend back to the full-length cut.
  const float compact = ease((reach - .04f - room) / (reach - .98f));
  const float theta = std::acos(std::clamp((room - .238f) / (axe ? .793f : .946f), .08f, .95f));
  const Key ready = {{-.364f, 1.014f + .035f * (key.hand.y - 1.f), .235f}, .31f, theta + .096f, key.edge};
  Key load, hit;
  if (strike == Strike::overhead) {
    load = {{-.481f, 1.836f, .208f}, -.59f, theta + .17f, key.edge};
    hit = {{-.448f, 1.705f, .337f}, 2.04f, theta, key.edge};
  } else if (strike == Strike::left) {
    load = {{-.282f, 1.287f, .208f}, 2.088f, theta + .17f, key.edge};
    hit = {{-.399f, 1.207f, .337f}, 1.322f, theta, key.edge};
  } else if (jab) {
    load = {{-.384f, 1.18f, .208f}, 1.371f, theta + .17f, key.edge};
    hit = {{-.501f, 1.314f, .337f}, 1.56f, theta, key.edge};
  } else {
    load = {{-.481f, 1.561f, .208f}, -.19f, theta + .17f, key.edge};
    hit = {{-.501f, 1.506f, .337f}, 1.842f, theta, key.edge};
  }
  const bool back = strike == Strike::left;
  const float through = back ? .265f : (jab ? 1.314f : 2.586f);
  const float rebound = back ? 1.825f : (jab ? 1.17f : .747f);
  const Key follow = {{-.344f, back ? 1.569f : 1.135f, .218f}, through, theta + .25f, key.edge};
  const Key stop = {{-.46f, back ? 1.17f : 1.51f, .182f}, rebound, theta + .096f, key.edge};
  const auto close = arc(ready, load, hit, follow, stop, .306f, .759f, phase, checked);
  key = blend(key, close, compact);
  // Round off the last two centimetres of travel as the blade binds.
  const float gap = room - weaponFront(key, axe) - key.hand.z;
  if (gap < .02f) {
    auto over = .02f - gap;
    key.hand.z -= over >= .04f ? -gap : over * over / .08f;
  }
  return key;
}

static WeaponPose strikePath(Strike strike, bool axe, float phase, float stride, float run, float breath,
                             float style, float bounce, bool checked) {
  const Key ready = {{-.348f, .959f + .076f * style + bounce, .28f + .17f * stride + .008f * breath},
                     (axe ? .676f : .94f) + .12f * style + .095f * stride + .012f * breath,
                     .113f - .23f * run,
                     -pi * .5f};
  if (phase >= 1 || phase <= 0)
    return ready;
  Key load, hit, follow, stop;
  float wind = .31f, end = .765f;
  if (axe && strike == Strike::overhead) {
    // Brace the shorter haft above the brow, drive the beard straight
    // through the contact point, then pull it free before the recovery.
    wind = .327f;
    end = .752f;
    load = {{-.291f, 1.782f, .226f}, -.683f, .052f, -1.57f};
    hit = {{-.131f, 1.332f, .686f}, 1.564f, .114f, -1.57f};
    follow = {{-.104f, .86f, .462f}, 2.418f, .149f, -1.54f};
    stop = {{-.269f, 1.42f, .41f}, .836f, -.056f, -1.32f};
  } else if (axe) {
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
  return arc(ready, load, hit, follow, stop, wind, end, phase, checked);
}

WeaponPose swingPose(Strike strike, bool axe, float phase, float stride, float run, float breath,
                     float style, float bounce, bool checked, float highGuard) {
  const auto cut = strikePath(strike, axe, phase, stride, run, breath, style, bounce, checked);
  if (highGuard <= 0 || strike == Strike::overhead)
    return cut;
  const auto raised = strikePath(Strike::overhead, axe, phase, stride, run, breath, style, bounce, checked);
  return blend(cut, raised, highGuard);
}

DrawPose drawPose(float phase, float bounce, float stride, float limit) {
  // Raise to the sight line, draw with the back, settle at the cheek,
  // then let the draw hand follow the string backwards after release.
  float open = bowOpen(phase, limit);
  float anchor = ease((std::min(phase, limit) - .161f) / .298f) * (1 - ease((phase - .673f) / .301f));
  float release = wave(phase, contact, .661f, .93f);
  V bow = {.18f - .274f * open - .025f * anchor, 1.023f + bounce + .456f * open,
           .456f + .234f * open + .086f * anchor - .078f * stride};
  V nock = bow + V{-.049f - .016f * anchor, .038f * anchor, -.201f - .464f * anchor};
  nock = nock + V{-.087f, .014f, -.098f} * release;
  nock = nock + V{-.102f, -.083f, .061f} * wave(phase, .701f, .83f, .987f);
  return {bow, nock, open, anchor, release};
}
} // namespace battle::people
