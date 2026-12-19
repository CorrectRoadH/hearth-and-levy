#include "people/character.hpp"
#include "people/skin.hpp"
#include <span>
#include "people/combat_pose.hpp"
#include "rts/direct.hpp"
#include "play/architecture.hpp"
#include "play/daylight.hpp"
#include "town/community.hpp"
#include <cstdio>
#include <cstdlib>
#include <ranges>
#include <fstream>

using namespace battle;
using namespace battle::people;

namespace {
int frames, frame;
std::ofstream report;
Grip current;
void check(bool ok, const char *what) {
  if (ok)
    return;
  std::fprintf(stderr, "First person test failed on grip %d at frame %d: %s\n", int(current), frame, what);
  std::exit(1);
}
float length(V v) {
  return std::sqrt(v.dot(v));
}
bool near(V a, V b, float tolerance = .00003f) {
  return length(a - b) < tolerance;
}
Basis joint(const iso_crowd_instance &raw, Joint j) {
  return readPose(raw.joints[unsigned(j)]);
}
struct Rig {
  rts::Actors scene;
  const Assets &assets;
  Characters people;
  WristSkin skin;
  std::vector<iso_crowd_piece> pieces;
  std::vector<V> fittedSkin, steel;
  Rig(const char *path)
      : scene(path, true, true), assets(rts::Architecture::assets(scene)), people(assets), skin(assets) {
    const auto sleeve = assets.id("grip-forearm"), guard = assets.id("vambrace");
    for (auto &vertex : assets.mesh.vertices)
      if (vertex.joint == sleeve || vertex.joint == guard) {
        auto &v = vertex.position;
        (vertex.joint == sleeve ? fittedSkin : steel).push_back({v[0], v[1], v[2]});
      }
    check(!fittedSkin.empty() && !steel.empty(), "forearm geometry missing");
  }
  int count(const char *name) const {
    return int(std::ranges::count(pieces, assets.id(name), &iso_crowd_piece::joint));
  }
  Basis first(const char *name) const {
    auto it = std::ranges::find(pieces, assets.id(name), &iso_crowd_piece::joint);
    check(it != pieces.end(), name);
    return readPose(it->transform);
  }
  void cycle(Person person, Loadout kit, Strike cut = Strike::right) {
    current = kit.grip();
    Motion m;
    person.fit(m);
    m.strike = cut;
    m.emptyLeft = kit.gear.shield == Shield::None && kit.gear.weapon != Weapon::Bow &&
                  current != Grip::LongSpear && current != Grip::Fists;
    m.emptyRight = kit.gear.weapon == Weapon::None && current != Grip::Fists;
    m.burden = kit.burden();
    Basis body = shift({-29.5f, 1.2f, -31.3f}) * yaw(.89f);
    ViewArms v;
    v.skin = &skin;
    V last[2]{}, lastElbow[2]{}, lastAxis[2]{};
    for (frame = 0; frame < 60; frame++) {
      ++frames;
      m.phase = frame / 59.f;
      float time = frame / 60.f;
      m.gait = 2 * pi * time;
      m.running = .45f;
      v.eye = body * shift({0, 1.64f * m.scale(), 0}) * pitch(.81f * std::sin(2 * pi * time));
      v.sway = {.006f * std::sin(4 * pi * time), .004f * std::cos(4 * pi * time)};
      iso_crowd_instance raw{}, out{};
      const auto palms = animateArms(m, raw, v, time, current, body);
      pieces.clear();
      skin.begin();
      people.compose(person, kit, m, body, .5f, time, 1, {1, 1, 1}, out, pieces, &v);
      for (auto j : {Joint::Hips, Joint::Head, Joint::Torso, Joint::LeftFoot, Joint::RightFoot})
        check(length(joint(out, j).x) == 0, "body visible inside camera");
      for (auto &piece : pieces) {
        const auto p = readPose(piece.transform);
        check(std::isfinite(p.p.dot(p.p)) && length(p.p - v.eye.p) < 4, "detached mesh");
        check(std::abs(p.x.dot(p.y.cross(p.z))) > .000001f, "collapsed active attachment");
      }
      const bool paired = current == Grip::Chop || current == Grip::Mine;
      const bool cart = current == Grip::Cart;
      const int hands = int(palms.closed[0]) + int(palms.closed[1]);
      const int drawing = current == Grip::Bow;
      const auto glove = kit.clothes.gloves;
      const auto *flex = skin.mesh();
      const int bare = glove == Gloves::None ? hands - drawing : 0;
      check((flex != nullptr) == (bare > 0), "incorrect flexible surface");
      if (flex) {
        check(flex->vertex_count % bare == 0 && flex->index_count % (3 * bare) == 0, "incomplete surface");
        if (!frame)
          for (uint32_t k = 0; k < flex->index_count; ++k)
            check(flex->indices[k] / (flex->vertex_count / bare) == k / (flex->index_count / bare),
                  "triangle crosses between hands");
      }
      for (int i = 0; i < 2; i++) {
        const Basis item = joint(raw, i ? Joint::MainHand : Joint::OffHand);
        const Basis palm = palms.hand[i];
        const Basis upper = joint(raw, i ? Joint::RightArm : Joint::LeftArm);
        const Basis lower = joint(raw, i ? Joint::RightForearm : Joint::LeftForearm);
        check(near(upper.at({0, -.34f, 0}), lower.p), "elbow gap");
        if (current == Grip::Bow && i) {
          check(length(lower.p - v.eye.p) > .28f * m.scale(), "elbow crossed the camera");
          if (frame)
            check(length(lower.p - lastElbow[i]) < .125f, "elbow flipped");
          lastElbow[i] = lower.p;
        }
        check(near(palm.p, item.p), "grip centre drift");
        if (palms.closed[i]) {
          check(near(lower.at({0, -forearmLength, 0}), palm.at(gripWrist(i))), "wrist gap");
          const auto forward = (palm.p - lower.at({0, -forearmLength, 0})).unit();
          const auto arm = lower.y.unit() * -1.f;
          const auto axis = palm.z.unit();
          const float rollCos = frame ? axis.dot(lastAxis[i]) : 1.f;
          check(std::abs(length(lower.y) / m.scale() - 1) < .0001f &&
                    std::abs(length(upper.y) / m.scale() - 1) < .0001f,
                "arm stretched");
          check(arm.dot(forward) > .56f && arm.dot(axis) > .36f, "wrist folded across the palm");
          check(rollCos > .79f, "palm flipped on the handle");
          // Measure the real baked sleeve vertices in the grip frame.
          // The handle is 36 mm across. Include the sword's wider pommel.
          bool armoured = kit.clothes.gloves == Gloves::Gauntlets;
          Basis sleeve = lower;
          if (!armoured && i)
            sleeve.x = sleeve.x * -1.f;
          const auto shaft = palm.y.unit();
          float gap = .3f;
          float farthest = -1.f;
          auto sleevePoint = [&](V point) {
            const auto offset = (point - palm.p) * (1 / m.scale());
            farthest = std::max(farthest, offset.dot(axis));
            float along = std::clamp(offset.dot(shaft), -.206f, .126f);
            gap = std::min(gap, length(offset - shaft * along) - .018f);
            if (current == Grip::Sword && i) {
              auto pommel = std::clamp(along, -.151f, -.126f);
              gap = std::min(gap, length(offset - shaft * pommel) - .036f);
            }
          };
          if (flex && !(drawing && i)) {
            const auto one = flex->vertex_count / bare;
            const auto *start = flex->vertices + (i && palms.closed[0] ? one : 0);
            for (const auto &vertex : std::span(start, one)) {
              check(vertex.source < assets.mesh.vertices.size(), "invalid grip source");
              const auto &rawPos = assets.mesh.vertices[vertex.source].position;
              const V rest{rawPos[0], rawPos[1], rawPos[2]};
              const float height = (gripWrist(0) - rest).dot({0, .31930879f, .94765073f});
              const V world{vertex.position[0], vertex.position[1], vertex.position[2]};
              const V normal{vertex.normal[0], vertex.normal[1], vertex.normal[2]};
              check(std::abs(length(normal) - 1.f) < .0001f && std::isfinite(world.dot(world)),
                    "invalid skin position or normal");
              if (height >= .03f && height < forearmLength)
                sleevePoint(world);
              if (height <= -.03f)
                check(near(world, palm.at({i ? -rest.x : rest.x, rest.y, rest.z})), "fingers left grip");
              if (height >= .044f && height <= .162f)
                check(std::abs((palm.at(gripWrist(i)) - world).dot(arm) - height * m.scale()) < .00003f,
                      "skin left forearm");
              if (height > .366f)
                check(std::abs((world - lower.p).dot(upper.y.unit()) -
                               (height - forearmLength) * m.scale()) < .00004f,
                      "skin left upper arm");
            }
          } else {
            for (V vertex : armoured ? steel : fittedSkin)
              sleevePoint(sleeve.at(vertex));
          }
          check(farthest < -.029f, "sleeve reached the knuckles");
          check(gap > .005f, "handle clips the forearm");
          if (report.is_open())
            report << int(person.body) << ',' << int(current) << ',' << int(cut) << ',' << frame << ',' << i
                   << ',' << arm.dot(forward) << ',' << arm.dot(axis) << ',' << rollCos << ',' << gap << ','
                   << length(lower.y) / m.scale() << '\n';
          lastAxis[i] = axis;
          if (current != Grip::Bow || i == 0)
            check(palm.y.unit().dot(item.y.unit()) > .999f, "grip tilted off handle");
        }
        if (cart)
          check(near(palm.p, body.at(V{i ? -.315f : .315f, .88f, .351f} * m.scale())),
                "cart moved with gaze");
        if (frame)
          check(length(palm.p - last[i]) < .195f, "grip jumped");
        last[i] = palm.p;
      }
      if (paired) {
        const V span = palms.hand[1].p - palms.hand[0].p;
        check(length(span.cross(palms.hand[1].y.unit())) < .00003f, "support hand left shaft");
        check(length(span) > .125f * m.scale() && length(span) < .145f * m.scale(), "two-hand spacing");
      }
      if (current == Grip::LongSpear) {
        const auto shaft = first("spear");
        const V span = palms.hand[0].p - palms.hand[1].p;
        check(hands == 2 && length(span.cross(shaft.y.unit())) < .00003f &&
                  near(shaft.at({0, -.34f, 0}), palms.hand[1].p), "fingers left the spear");
        check(length(span) > .22f * m.scale() && length(span) < .41f * m.scale(),
              "crushed or overextended guide hand");
      }
      check(count("draw-fingers") == drawing, "wrong drawing hand");
      check(count("grasp") == 0, "rigid bare hand");
      check(count("plated") == int(glove == Gloves::Gauntlets) * (hands - drawing) &&
                count("gloved") == int(glove == Gloves::Leather) * (hands - drawing),
            "missing glove");
      check(count("vambrace") == int(glove == Gloves::Gauntlets) * hands, "missing forearm plate");
      check(count("grip-forearm") ==
                int(glove == Gloves::Leather) * hands + (glove == Gloves::None ? drawing : 0),
            "missing forearm");
      if (drawing) {
        check(count("string") == 2 && count("bow") == 1 && count("quiver") == 0, "bow assembly");
        if (m.phase < contact) {
          const auto nock = first("string").p;
          check(near(nock, palms.hand[1].p), "drawing fingers left string");
          const auto arrow = first("arrow");
          check(near(arrow.at({0, -.731f, 0}), nock), "arrow left nock");
        }
      }
      if (cart) {
        check(count("wheel") == 2 && count("handcart") == 1, "cart assembly");
        if (kit.gear.cargo == Cargo::Stone)
          check(count("stone-basket") == 4 && count("strongbox") == 0, "load");
        if (kit.gear.cargo == Cargo::None)
          check(count("strongbox") == 2 && count("stone-basket") == 0, "manifest disclosure");
      }
    }
  }
};

// Use the actual forged meshes. A centreline check alone misses the axe
// beard, the poll and the quillons as the wrist turns over.
void incomingCuts(const Assets &assets) {
  int samples = 0;
  for (bool axe : {false, true}) {
    current = axe ? Grip::BattleAxe : Grip::Sword;
    std::vector<V> blade;
    for (const auto &v : assets.mesh.vertices)
      if (v.joint == unsigned(axe ? Joint::Axe : Joint::MainHand))
        blade.push_back({v.position[0], v.position[1], v.position[2]});
    check(!blade.empty(), "weapon geometry missing");
    for (auto cut : {Strike::right, Strike::left, Strike::thrust, Strike::overhead}) {
      for (float room : {.47f, .59f, .75f, .97f, 1.14f, 1.28f, 1.54f}) {
        Motion u;
        u.strike = cut;
        u.swingRoom = room;
        u.sampledPhase = true;
        u.seed = .427f;
        u.stature = 1.f / u.scale();
        stepFeet(u, true);
        V follow;
        for (bool checked : {false, true}) {
          u.checked = checked;
          V previous;
          for (frame = 0; frame <= 60; ++frame) {
            u.phase = frame == 35 ? contact : frame / 60.f;
            iso_crowd_instance pose;
            animate(u, pose, 1, u.phase, 31, current);
            const auto item = joint(pose, Joint::MainHand);
            check(item.p.z > .055f, "grip behind chest");
            check(frame == 0 || length(item.p - previous) < .13f, "jump in grip position");
            check(std::abs(length(item.y) - 1.f) < .001f, "weapon changed length");
            previous = item.p;
            float front = -2;
            for (V vertex : blade)
              front = std::max(front, item.at(vertex).z);
            check(front <= room + .001f, "weapon through guard");
            if (u.phase == contact && room <= 1.28f)
              check(front > room - .07f, "cut stopped before contact");
            if (frame == 45) {
              const V tip = item.at({0, axe ? .72f : .94f, 0});
              if (checked)
                check(length(tip - follow) > .09f, "blocked cut followed through");
              else
                follow = tip;
            }
            ++samples;
          }
        }
      }
    }
  }
  std::printf("%d incoming sword and axe poses checked against weapon geometry.\n", samples);
}

// Replay a point-blank overhead parry through the renderer's real actor
// path, including the frame where the owner starts lowering the shield.
void shieldRecovery(Rig &r) {
  using namespace battle::rts;
  Settings settings;
  settings.fog = false;
  settings.slots[1].faction = Faction::Medieval;
  World w(settings, [](World &town) {
    town.spawn(Kind::Worker, 0, {-.605f, 0});
    town.spawn(Kind::Guard, 1, {.605f, 0});
  });
  auto &attacker = w.objects[w.actors[0]];
  auto &guard = w.objects[w.actors[1]];
  while (!canWearArmour(bodyFor(guard.appearance)))
    ++guard.appearance;
  attacker.swing = 0;
  attacker.strike = Strike::overhead;
  attacker.checked = true;
  guard.stance = Stance::Guard;
  guard.parrying = contactTick(attacker);
  Screen screen;
  screen.subject = guard.id;
  screen.brace = 1;
  screen.lens.eye[0] = guard.p.x;
  screen.lens.eye[1] = heightAt(guard.p.x, guard.p.z) + eyeHeight(guard);
  screen.lens.eye[2] = guard.p.z;
  screen.lens.yaw = guard.angle;
  screen.lens.pitch = -.217f;
  w.tick = guard.parrying + 1;
  auto clearance = [&]() {
    const auto crowd = r.scene.draw(w, 1, 0, screen);
    check(crowd.count == (screen.subject ? 3u : 2u), "missing duellist");
    const auto axe = joint(crowd.instances[0], Joint::Axe);
    check(length(axe.y) > .8f, "attacker lost axe");
    float nearest = 10.f;
    for (const auto &v : r.assets.mesh.vertices)
      if (v.joint == unsigned(Joint::Axe))
        nearest = std::min(nearest, guard.p.x - axe.at({v.position[0], v.position[1], v.position[2]}).x);
    return nearest;
  };
  float contactGap = clearance();
  check(contactGap > .4f && contactGap < .61f, "axe did not meet the guard");
  ++w.tick;
  guard.stance = Stance::Ready;
  screen.brace = .25f;
  check(clearance() > .4f, "axe slipped behind the shield during recovery");
  guard.stance = Stance::Auto;
  screen.subject = 0;
  check(clearance() < .3f, "first-person correction leaked into ordinary combat");
  r.scene.reset();
}

// An empty street at night still needs a real ray-traced perspective
// frame. The controlled resident is hidden while resting inside.
void shelter(Rig &r) {
  using namespace battle::rts;
  Settings settings;
  World w(settings, [](World &town) {
    town.managed = true;
    town.spawn(Kind::Worker, 0, {0, -3});
    town.spawn(Kind::House, 0, {});
  });
  Community community(w);
  auto &worker = w.objects[w.actors.front()];
  worker.inside = w.structures.front();
  worker.stance = Stance::Ready;
  Screen screen;
  screen.subject = worker.id;
  screen.lens.eye[2] = worker.p.z;
  screen.lens.eye[1] = heightAt(0, worker.p.z) + eyeHeight(worker);
  screen.lens.yaw = pi;
  screen.lens.pitch = -.09f;
  iso_frame picture{};
  auto crowd = r.scene.draw(w, 0, 0, screen);
  r.scene.perspective(screen, picture);
  check(crowd.count == 1 && picture.perspective == &screen.lens && screen.lens.instance_visibility &&
            !screen.lens.instance_visibility[0] && !screen.lens.foreground,
        "visible body or missing camera while resting");
  for (size_t i = 0; i < crowd.piece_count; ++i)
    check(!screen.lens.piece_visibility[i], "helmet or tool remained on street while inside");
  worker.inside = 0;
  ++w.tick;
  crowd = r.scene.draw(w, 0, 0, screen);
  r.scene.perspective(screen, picture);
  // Empty hands are ordinary posed joints. Drawing the axe also binds a
  // deformed wrist in the same first-person visibility layer.
  check(crowd.count == 2 && screen.lens.instance_visibility[1] == (ISO_PRIMARY | ISO_FOREGROUND),
        "missing arms after leaving shelter");
  worker.stance = Stance::WindUp;
  worker.stanceSince = w.tick;
  ++w.tick;
  crowd = r.scene.draw(w, 0, 0, screen);
  r.scene.perspective(screen, picture);
  check(crowd.count == 2 && screen.lens.foreground &&
            screen.lens.instance_visibility[1] == (ISO_PRIMARY | ISO_FOREGROUND),
        "missing wrist when drawing a weapon after shelter");
  r.scene.reset();
}

void release() {
  // The same frame sampled immediately either side of an early release
  // must agree for the wearer and for another player looking at them.
  for (int held = 1; held <= rts::drive::heavyTicks; held++) {
    const float phase = .32f * ease(float(held) / rts::drive::heavyTicks);
    for (bool axe : {false, true}) {
      auto heldPose = swingPose(Strike::overhead, axe, phase, 0, 0, 0, .5f, 0, false);
      for (auto side : {Strike::left, Strike::right}) {
        auto cut = swingPose(side, axe, phase, 0, 0, 0, .5f, 0, false, 1.f);
        check(near(heldPose.hand, cut.hand) && std::abs(cut.tilt - heldPose.tilt) < .0001f, "attack reset");
      }
    }
  }
  for (int held = rts::drive::minDraw; held <= rts::drive::drawTicks; held++) {
    const float phase = (contact - .028f) * held / rts::drive::drawTicks;
    auto before = drawPose(phase, 0, 0), after = drawPose(contact, 0, 0, phase);
    check(near(before.nock, after.nock) && near(before.bow, after.bow), "partial draw stretched");
    Motion m;
    iso_crowd_instance pose{};
    m.phase = phase;
    auto a = animateArms(m, pose, {}, 0, Grip::Bow, {});
    m.phase = contact;
    m.drawLimit = phase;
    auto b = animateArms(m, pose, {}, 0, Grip::Bow, {});
    for (int i = 0; i < 2; i++)
      check(near(a.hand[i].p, b.hand[i].p), "first person draw reset");
  }
}
void lightTown(Rig &rig) {
  using namespace battle::rts;
  const auto &art = rig.assets;
  const auto &glass = art.lamps[art.id("house-joinery")];
  check(glass.size() == 1 && art.lamps[art.id("keep-wall")].size() == 2, "missing baked lanterns");
  Settings settings;
  settings.fog = true;
  settings.slots[1].faction = Faction::Medieval;
  World w(settings, [](World &town) { town.spawn(Kind::House, 1, {2, 3}); });
  auto &home = w.objects[w.structures.front()];
  home.angle = .77f;
  Screen screen;
  Daylight daylight;
  iso_frame picture = ISO_INIT(iso_frame);
  iso_crowd crowd{};
  picture.crowd = &crowd;
  constexpr int midnight = Community::day * 3 / 4;
  auto update = [&](int tick) {
    rig.scene.begin();
    Architecture::draw(rig.scene, w, 0, screen);
    crowd = rig.scene.finish();
    daylight.apply(picture, art, tick);
  };
  update(midnight);
  check(picture.lamp_count == 0 && !picture.lamps, "unseen structures emit light");
  w.sight[0].reveal(home.p, 5);
  update(midnight);
  check(picture.sun_elevation < -.2f && picture.lamp_count == 1 && picture.lamps,
        "failed to light up at midnight");
  const auto &lamp = picture.lamps[0];
  auto p = yaw(home.angle).at(glass.front());
  check(std::abs(lamp.position[0] - home.p.x - p.x) < 1.e-5f &&
            std::abs(lamp.position[2] - home.p.z - p.z) < 1.e-5f && lamp.colour[0] > lamp.colour[1] &&
            lamp.colour[1] > lamp.colour[2],
        "misaligned fixture");
  screen.subject = 1;
  picture.perspective = &screen.lens;
  update(midnight);
  check(picture.lamp_count == 1, "light disappeared on takeover");
  update(Community::day / 4);
  check(!picture.lamp_count && !picture.lamps && picture.sun_elevation > .8f, "lamp still lit at noon");
  home.built = 0;
  update(midnight);
  check(!picture.lamp_count, "bare foundation has a fixture");
  home.built = spec(Kind::House).seconds * tickRate * 100;
  picture.perspective = nullptr;
  screen.subject = 0;
  for (auto &cell : w.sight[0].tiles)
    cell = 1;
  update(midnight);
  check(!picture.lamp_count, "last-known building leaks light through fog");
}
} // namespace
int main(int argc, char **argv) {
  check(argc == 2 || argc == 3, "assets directory and optional grip report");
  if (argc == 3) {
    report.open(argv[2]);
    check(report.is_open(), "unable to create grip report");
    report << "body,grip,cut,frame,side,alignment,advance,continuity,clearance,extension\n";
  }
  Rig r(argv[1]);
  lightTown(r);
  incomingCuts(r.assets);
  shieldRecovery(r);
  shelter(r);
  for (auto person : {Person{}, Person{Body::Female, Hair::Tied, Beard::None, .14f, .947f}}) {
    Loadout kit;
    kit.clothes.gloves = Gloves::Leather;
    for (auto [action, weapon] : {std::pair{Action::Fell, Weapon::Axe},
                                  {Action::Mine, Weapon::Pick},
                                  {Action::Build, Weapon::Hammer},
                                  {Action::Reap, Weapon::Sickle},
                                  {Action::Shear, Weapon::Shears},
                                  {Action::Harvest, Weapon::None},
                                  {Action::Sow, Weapon::None}}) {
      kit.action = action;
      kit.gear = {weapon};
      if (action == Action::Sow)
        kit.gear.cargo = Cargo::Seeds;
      r.cycle(person, kit);
    }
    kit.clothes.gloves = Gloves::None;
    for (auto cargo : {Cargo::None, Cargo::Stone, Cargo::Logs, Cargo::Fruit, Cargo::Grain}) {
      kit.gear = {Weapon::None, Shield::None, cargo};
      kit.action = Action::Push;
      r.cycle(person, kit);
      if (cargo != Cargo::None) {
        kit.action = Action::Haul;
        r.cycle(person, kit);
      }
    }
    kit.action = Action::Fight;
    kit.gear = {Weapon::Axe};
    for (auto cut : {Strike::right, Strike::left, Strike::overhead})
      r.cycle(person, kit, cut);
  }
  Loadout kit;
  kit.clothes = Clothing::harness(27);
  kit.clothes.gloves = Gloves::Gauntlets;
  kit.action = Action::Fight;
  for (auto glove : {Gloves::None, Gloves::Gauntlets}) {
    kit.clothes.gloves = glove;
    kit.gear = {Weapon::Spear};
    r.cycle({}, kit, Strike::thrust);
    kit.gear = {};
    r.cycle({}, kit, Strike::right);
  }
  for (auto weapon : {Weapon::Bow, Weapon::Spear, Weapon::Sword, Weapon::Axe}) {
    kit.gear = {weapon, weapon == Weapon::Bow ? Shield::None : Shield::Heater};
    if (weapon == Weapon::Bow || weapon == Weapon::Spear)
      r.cycle({}, kit, Strike::thrust);
    else
      for (auto cut : {Strike::right, Strike::left, Strike::overhead})
        r.cycle({}, kit, cut);
  }
  release();
  std::printf(
      "%d close camera poses, %zu library vertices, %zu triangles. Grips, releases and cargo passed.\n",
      frames, r.assets.mesh.vertices.size(), r.assets.mesh.indices.size() / 3);
}
