#include "view_arms.hpp"
#include "combat_pose.hpp"
#include "improvised.hpp"
#include "kinematics.hpp"
#include "work.hpp"

namespace battle::people {
namespace {
V mix(V a, V b, float t) {
  return a + (b - a) * t;
}
// Project the elbow-to-grip direction into the plane normal to the
// handle. The fingers can rotate around that handle without leaving it.
// Keep the thumb on the same side through a straight, end-on thrust.
Basis seatedGrip(Basis axis, V fore, int side) {
  const float z = fore.dot(axis.z);
  const float preferred = (side ? 1.f : -1.f) * (.42f + 1.18f * ease((.53f - z) / .94f));
  const auto guide = axis * yaw(preferred);
  // When the blade and arm line up the projection vanishes. Anchor
  // that singular pose to the side of the thrust, then turn through it.
  const float correction = std::atan2(fore.dot(guide.x), std::max(.48f, fore.dot(guide.z) + .41f));
  return guide * yaw(correction);
}
V elbowAt(V shoulder, V end, V pole, float lower) {
  const V delta = end - shoulder, dir = delta.unit();
  const float reach = std::sqrt(delta.dot(delta));
  const float along =
      std::clamp(.5f * (reach + (.34f * .34f - lower * lower) / std::max(.085f, reach)), 0.f, .34f);
  return shoulder + dir * along +
         (pole - dir * dir.dot(pole)).unit() * std::sqrt(std::max(.00001f, .34f * .34f - along * along));
}

struct Hands {
  V support{.437f, -.334f, .401f}, grip{-.296f, -.213f, .498f};
  float tilt = .72f, sweep = .13f, edge = -pi * .5f;
  float shield = .39f, bank = .06f, draw = 0;
};

Hands fencing(const Motion &u, const ViewArms &v, Grip grip) {
  Hands h;
  if (grip == Grip::LongSpear) {
    auto spear = thrustPose(u.phase, 0, v.dash, v.brace, true);
    h.grip = spear.rear;
    h.support = spear.front;
    h.sweep = spear.sweep;
    h.tilt = spear.tilt;
    return h;
  }
  bool axe = grip == Grip::BattleAxe;
  bool spear = grip == Grip::Spear;
  h.tilt = spear ? 1.36f : axe ? .56f : .87f;
  h.sweep = spear ? .216f : axe ? .14f : .061f;
  if (!spear) {
    // Low carry outside the line of sight. The hand and crossguard stay
    // visible, leaving the opponent's weapon shoulder unobstructed.
    h.grip = {-.326f, -.239f, .536f};
  }
  h.grip = mix(h.grip, {-.27f, -.355f, .302f}, v.dash);
  h.tilt += v.dash * .427f;
  if (spear)
    h.grip.y -= .071f;
  if (u.phase > 0 && u.phase < 1 && v.bash < .01f) {
    auto cut = swingPose(u.strike, axe, u.phase, 0, 0, 0, u.seed, 0, u.checked, u.highGuard);
    if (!spear && u.swingRoom < 2.f)
      cut = closeCut(cut, u.strike, axe, u.phase, u.swingRoom, u.checked);
    // Use the same wrist rotations and contact key as the public pose.
    // Shorten travel behind the shoulder so the near plane stays clear.
    float arc = ease(u.phase / .27f) * (1 - ease((u.phase - .77f) / .23f));
    h.grip = mix(h.grip, {cut.hand.x * .82f, (cut.hand.y - 1.53f) * .46f, .262f + .49f * cut.hand.z}, arc);
    h.tilt = std::lerp(h.tilt, cut.tilt, arc);
    h.sweep = std::lerp(h.sweep, cut.sweep, arc);
    h.edge = std::lerp(h.edge, cut.edge, arc);
    h.support = h.support + V{.06f, -.058f, -.071f} * arc;
  }
  h.support = mix(h.support, {.238f, -.225f, .451f}, v.brace);
  h.support = h.support + V{-.115f, .084f, .134f} * v.bash;
  h.shield -= .27f * v.brace;
  h.bank -= .217f * v.brace;
  h.grip = mix(h.grip, {-.397f, -.202f, .313f}, v.brace);
  h.tilt -= .34f * v.brace;
  if (u.emptyLeft) {
    h.support = mix({.315f, -.45f, .285f}, {.16f, -.133f, .422f}, v.brace);
    h.grip = mix(h.grip, {-.249f, -.146f, .447f}, v.brace);
    h.tilt = std::lerp(h.tilt, 1.05f, v.brace);
    h.sweep = std::lerp(h.sweep, 1.08f, v.brace);
  }
  return h;
}
Hands archery(const Motion &u) {
  Hands h;
  const bool loosed = u.phase >= contact;
  float pull = ease(std::min(u.phase, u.drawLimit) / (contact - .028f));
  if (loosed)
    pull *= 1 - ease((u.phase - .628f) / .332f);
  const float release = wave(u.phase, contact, .701f, .937f);
  h.draw = pull;
  h.support = mix({.285f, -.265f, .49f}, {.052f, -.136f, .594f}, pull);
  h.bank = .44f - .402f * bowOpen(u.phase, u.drawLimit);
  // Both hands constrain one nock point. The armoury calculates the six
  // stave bends and the two string lengths from these same sockets.
  h.grip = h.support + mix({-.233f, .011f, -.223f}, {-.135f, .053f, -.703f}, pull);
  // Bring the draw beside the cheek before it crosses the eye plane.
  // The shoulder and elbow turn back, then settle into the anchor.
  h.grip.x -= .106f * wave(pull, .08f, .672f, 1.f);
  h.grip = h.grip + V{-.042f, -.016f, -.051f} * release;
  h.support.y += .016f * release;
  h.tilt = pi * .5f;
  return h;
}
Hands labour(const Motion &u, Grip grip) {
  Hands h;
  if (grip == Grip::Cart) {
    h.support = {.315f, -.43f, .426f};
    h.grip = {-.315f, -.43f, .426f};
    return h;
  }
  auto pose = workPose(grip, u.phase, 0, 0, u.running, u.targetDistance);
  h.tilt = pose.tilt;
  h.sweep = pose.sweep;
  h.edge = pose.edge;
  h.grip = pose.hands[1];
  h.support = pose.hands[0];
  const bool cargo = grip >= Grip::Carry;
  const float up = cargo ? 1.26f : 1.31f;
  const float scale = cargo ? 1.f : .63f;
  const V shift{0, -up * scale, cargo ? .108f : .132f};
  h.grip = h.grip * scale + shift;
  h.support = h.support * scale + shift;
  if (grip == Grip::Chop || grip == Grip::Mine) {
    // The distant worker reaches for the tool at the start of each
    // cycle. In hand view both grips stay on its shaft throughout.
    const V shaft = (yaw(h.sweep) * pitch(h.tilt)).y;
    const float spacing = std::clamp((pose.hands[1] - pose.hands[0]).dot(shaft), .129f, .142f);
    h.support = h.grip - shaft * spacing;
  }
  return h;
}
} // namespace

HandSockets animateArms(const Motion &u, iso_crowd_instance &out, const ViewArms &view, float time,
                        Grip grip, Basis body) {
  HandSockets sockets;
  out = {};
  out.seed = u.seed;
  out.weather_colour[0] = .137f;
  out.weather_colour[1] = .0027f;
  out.weather_colour[2] = .003f;
  out.weather_amount = (1.f - .01f * u.hp) * .89f;
  const float scale = u.scale();
  auto root = scaled(view.eye, scale, scale, scale);
  const bool bow = grip == Grip::Bow;
  const bool civilian=improvised(grip);
  ImprovisedPose fight{};
  auto hands = civilian ? Hands{} :
               bow ? archery(u)
                 : (grip>=Grip::Relaxed||grip==Grip::Cart) ? labour(u,grip) : fencing(u,view,grip);
  if(civilian){
    fight=improvisedPose(u,grip,u.phase,view.brace,view.dash,0,0,true);
    hands.support=fight.palm[0];
    hands.grip=fight.palm[1];
    hands.tilt=fight.tilt;
    hands.sweep=fight.sweep;
    hands.edge=0;
  }
  const float focus = bow ? 1.f - .9f * bowOpen(u.phase, u.drawLimit) : 1.f;
  const float stride = std::sin(u.gait) * u.running;
  const float stepLift = -std::cos(2 * u.gait) * u.running;
  const float breath = std::sin(1.71f * time + u.seed * 6.28f);
  V shiftBy{.009f * stride + .003f * breath + view.sway.x,
            .009f * stepLift + .0036f * breath + view.sway.z - .052f * view.recoil, -.058f * view.recoil};
  auto set = [&](Joint id, Basis frame) { writePose(out.joints[unsigned(id)], root * frame); };
  for (int side = 0; side < 2; ++side) {
    const float sign = side ? -1.f : 1.f;
    V shoulder{.191f * sign, -.221f, -.028f};
    if (bow && side) {
      // Turn the ribcage as the draw reaches the cheek. Holding the
      // shoulder forward folds the forearm through the elbow pole.
      shoulder = mix({-.19f, -.246f, -.072f}, {-.144f, -.211f, -.257f}, ease(hands.draw / .75f));
    }
    V hand = (side ? hands.grip : hands.support) + shiftBy * focus;
    auto reach = hand - shoulder;
    if (reach.dot(reach) > .67f * .67f)
      hand = shoulder + reach.unit() * .67f;
    bool paired = grip == Grip::Chop || grip == Grip::Mine || grip == Grip::LongSpear;
    bool closed = (side && !u.emptyRight) || (!side && !u.emptyLeft) || paired;
    if(grip==Grip::Throw&&side&&!stoneInHand(u))closed=false;
    Basis axis = yaw(hands.sweep) * pitch(hands.tilt);
    Basis item = side || paired ? axis * yaw(hands.edge)
                 : bow          ? roll(hands.bank)
                                : yaw(hands.shield) * pitch(hands.bank);
    item.p = hand;
    Basis socket = item;
    if (grip == Grip::Cart) {
      // A loaded cart stays on the road when the trader looks up or
      // down. Solve both grips in the same frame as the wooden handles.
      auto local = [&](V v) { return V{v.dot(view.eye.x), v.dot(view.eye.y), v.dot(view.eye.z)}; };
      auto position = [&](V p) { return local(body.at(p * scale) - view.eye.p) * (1.f / scale); };
      hand = position({sign * .315f, .88f, .351f});
      shoulder = position({sign * .192f, 1.39f, -.012f});
      socket = {local(body.x), local(body.z), local(body.y) * -1.f, hand};
      item = socket;
      closed = true;
    } else if (bow && side) {
      socket = shift(hand) * yaw(.71f);
    } else if (side || paired) {
      socket = axis;
      socket.p = hand;
    }
    V pole = bow && side ? mix({-1.8f, -.455f, -.3f}, {-1.3f, -.74f, -1.73f}, hands.draw)
                         : V{sign * 1.17f, -.74f, -.42f};
    if(civilian)pole=fight.pole[side];
    if (grip == Grip::Cart)
      pole = socket.x * (sign * .47f) + socket.z * .41f - socket.y;
    const float lower = closed ? forearmLength : .34f;
    V wristPoint = hand;
    V elbow = elbowAt(shoulder, hand, pole, .34f);
    if (closed) {
      if(grip==Grip::Fists||(grip==Grip::Throw&&side)){
        // A closed fist turns about the forearm rather than a vertical
        // shaft. Keep the striking knuckles in line with the wrist.
        auto aim=((hand-elbow).unit()+V{0,0,.88f}).unit();
        // Turn the padded knuckles towards the opponent as the palm
        // rolls over. At guard the fingers curl in towards the body.
        if(grip==Grip::Fists)aim=mix(aim,hand.unit(),.77f).unit();
        auto across=V{0,1,0}.cross(aim).unit();
        socket=Basis{across,aim.cross(across),aim,hand}*roll(fight.roll[side]);
        item=socket;
      }else if (!(bow && side))
        socket = seatedGrip(socket, (hand - elbow).unit(), side);
      wristPoint = socket.at(gripWrist(side));
      elbow = elbowAt(shoulder, wristPoint, pole, lower);
      // In the grip frame, Z must always point away from the forearm.
      // Limit side flexion and deviation independently so the pommel
      // can never sweep back through the wrist during a follow-through.
      const V fore = (wristPoint - elbow).unit();
      const float x = std::clamp(fore.dot(socket.x), -.354f, .354f);
      const float y = std::clamp(fore.dot(socket.y), -.284f, .852f);
      const V direction = socket.dir({x, y, std::sqrt(1.f - x * x - y * y)});
      elbow = wristPoint - direction * lower;
      // Preserve both bone lengths. The shoulder follows the movement
      // of the chest. Draw back a long one-handed reach at full extension.
      const auto pivot = elbow + (shoulder - elbow).unit() * .34f;
      const auto follow = pivot - shoulder;
      const float travel = std::sqrt(follow.dot(follow));
      V limit{};
      if (side && !paired && !bow && grip != Grip::Cart && travel > .107f)
        limit = follow * ((travel - .107f) / travel);
      shoulder = pivot - limit;
      elbow = elbow - limit;
      wristPoint = wristPoint - limit;
      item.p = socket.p = hand - limit;
    }
    sockets.closed[side] = closed;
    sockets.hand[side] = root * socket;
    auto wrist = limb(elbow, wristPoint, lower);
    if (closed) {
      const float rotation = std::atan2(socket.y.dot(wrist.x), std::max(.14f, socket.y.dot(wrist.z)));
      wrist = wrist * yaw(rotation);
    }
    set(side ? Joint::RightArm : Joint::LeftArm, limb(shoulder, elbow, .34f));
    set(side ? Joint::RightForearm : Joint::LeftForearm, wrist);
    set(side ? Joint::MainHand : Joint::OffHand, item);
  }
  return sockets;
}
} // namespace battle::people
