#include "town_fixture.hpp"
#include "rts/homes.hpp"
#include "rts/archery.hpp"
#include "terrain.hpp"
#include <limits>

using namespace town_test;
using battle::pi;
namespace {
struct Pilot : Game {
  int foe = host.view(1).adults.front().id;
  Object &rival = w.objects[foe];
  void begin() {
    send({Verb::Possess, 0, id});
    check(t.control.resident == id && u.controlled(), "takeover");
  }
  void end() {
    send({Verb::Relinquish, 0, id});
    check(!t.control.resident && !u.controlled(), "release");
  }
  void pose(Point p, float yaw = 0) {
    u.p = u.prev = u.anchor = p;
    u.angle = u.lastAngle = yaw;
    u.doorway = 0;
    w.rebuild();
  }
  void input(int keys, float yaw = 0, float pitch = 0, int ticks = 1) {
    while (ticks--) {
      send({Verb::Direct, keys, id, {yaw, pitch}});
      step();
    }
  }
  void mirror() {
    auto bytes = snapshot(w, t, 0);
    World copy(config(), [](World &world) { world.managed = true; });
    TownView ledger;
    wire::Reader read(bytes.data);
    receiveView(read, copy, ledger, 0);
    auto &remote = copy.objects[id];
    check(ledger.control == t.control && remote.arms == u.arms && remote.stones == u.stones &&
              remote.loosedStone == (u.swing >= 0 && u.loosedStone) &&
              u.stance == remote.stance && u.swing == remote.swing &&
              u.strike == remote.strike && u.parrying == remote.parrying &&
              u.stanceSince == remote.stanceSince && u.preparation == remote.preparation &&
              std::abs(u.lookPitch - remote.lookPitch) < .001f,
          "owner snapshot");
    check(w.missiles.size() == copy.missiles.size(), "arrow visibility");
    check(w.shafts.size() == copy.shafts.size(), "embedded shaft missing");
    if (!w.shafts.empty()) {
      const auto &a = w.shafts.back();
      const auto &b = copy.shafts.back();
      check(a.surface == b.surface && a.tick == b.tick && (a.p - b.p).sq() < .000001f &&
                std::abs(battle::wrap(a.yaw - b.yaw)) < .0002f && a.pitch == b.pitch &&
                a.height == b.height,
            "impact drift");
    }
    if (!w.missiles.empty())
      check(w.missiles[0].draw == copy.missiles[0].draw && w.missiles[0].stone == copy.missiles[0].stone &&
                w.missiles[0].endHeight == copy.missiles[0].endHeight,
            "free arrow replication");
  }
  void equip(Job job, Resource watchWeapon = Resource::Sword, bool bringShield = true) {
    const auto weapon = job == Job::Archer ? Resource::Bow : watchWeapon;
    const auto role = job == Job::Archer ? Bowman : weapon == Resource::WarSpear ? Spear : Guard;
    spawn(Forge, {0, -9});
    spawn(job == Job::Archer ? Range : Barracks, {-9, -6});
    side.ore = 4;
    if (role == Guard && bringShield)
      ++const_cast<Resident &>(r()).possessions[Resource::Shield];
    send({Verb::Reserve, int(weapon), 8});
    set(Job::Smith);
    until([&] { return t.armoury[weapon] == 1; });
    set(job);
    until([&] { return u.kind == role; });
    check(!t.armoury[weapon] && u.arms.weapon == weapon && r().equipped.loan(weapon) &&
              u.shield() == (role == Guard && bringShield) && !r().possessions[Resource::Shield] &&
              !r().equipped.loan(Resource::Shield) && side.population == 4,
          "training must draw the forged weapon and retain ownership of a personal shield");
    begin();
    pose({-11, -18});
    rival.p = rival.prev = rival.anchor = {-11, -16.73f};
    check(host.request(1, {Verb::Possess, 0, foe}).empty(), "second player takeover");
    w.rebuild();
    step(4);
  }
};

void authority() {
  Pilot g;
  check(!g.host.request(1, {Verb::Possess, 0, g.id}).empty(), "rival takeover");
  check(!g.host.request(0, {Verb::Possess, 0, g.side.base}).empty(), "building takeover");
  check(!g.host.request(0, {Verb::Direct, drive::Attack, g.id}).empty(), "unclaimed input");
  g.begin();
  check(!g.host.request(0, {Verb::Possess, 0, g.t.adults[1].id}).empty(), "second simultaneous body");
  check(!g.host.request(1, {Verb::Direct, drive::Attack, g.id}).empty(), "remote input");
  check(!g.host.request(0, {Verb::Direct, 1024, g.id}).empty(), "unknown input");
  check(!g.host.request(0, {Verb::Direct, 0, g.id, {0, std::numeric_limits<float>::quiet_NaN()}}).empty(),
        "invalid pitch");
  check(!g.host.request(0, {Verb::Direct, 0, g.id, {std::numeric_limits<float>::infinity(), 0}}).empty(),
        "invalid yaw");
  check(!g.host.request(0, {Verb::Direct, drive::Use | drive::Personal, g.id}).empty(),
        "conflicting contracts");
  check(!g.host.request(0, {Verb::Direct, 0, g.id, {0, 2}}).empty(), "invalid aim");
  check(!g.host.request(0, {Verb::Assign, int(Job::Smith), 0, {}, {g.id}}).empty(),
        "orders override a player");
  g.pose({-11, -18});
  g.input(drive::Forward | drive::Sprint, 0, .23f, 6);
  check(g.u.p.z > -16.8f && g.t.control.stamina < drive::full, "sprint and stamina");
  g.mirror();
  int stamina = g.u.endurance;
  g.end();
  g.begin();
  check(g.u.endurance == stamina, "re-entry restored stamina");
  g.input(drive::Forward | drive::Attack);
  g.step(drive::stale + 1);
  check(!g.u.velocity.sq() && g.u.swing < 0, "stale movement or attack");
  g.step(drive::releaseAfter);
  check(!g.u.controlled() && !g.t.control.resident, "lost control session did not expire");
  g.begin();
  g.host.disconnect(0);
  check(!g.u.controlled() && !g.t.control.resident, "disconnect retained control");
}

void wakeUp() {
  for (int type = 0; type < 5; type++)
    for (int plan = 0; plan < 3; plan++) {
      Pilot g;
      g.step(20);
      check(g.w.valid(g.family().house), "test household needs a house");
      auto &home = g.w.objects[g.family().house];
      auto faction = type < 3 ? Faction(type) : Faction::Medieval;
      g.w.config.slots[0].faction = faction;
      home.kind = type == 4 ? Manor : type == 3 ? Hall : House;
      home.angle = .434f;
      home.housePlan = uint8_t(plan);
      home.built = spec(home.kind).seconds * tickRate * 100;
      g.w.rebuild();
      home.sheltered.push_back(g.id);
      g.u.inside = home.id;
      g.u.prev = g.u.p = homeDoor(home, faction);
      World copy(g.w.config, [](World &world) { world.managed = true; });
      TownView ledger;
      auto update = [&]() {
        auto bytes = snapshot(g.w, g.t, 0);
        wire::Reader read(bytes.data);
        receiveView(read, copy, ledger, 0);
      };
      update();
      g.begin();
      check(g.u.inside == 0, "remained in household");
      check(!g.u.doorway, "remained in doorway");
      check(std::ranges::find(home.sheltered, g.id) == home.sheltered.end(), "still sheltered");
      check(g.w.nav.clear(g.u.p) && distance(g.u.p, home.p) > home.radius() + .65f &&
                distance(g.u.p, g.u.prev) < .001f,
            "woke inside the building");
      g.input(0, home.angle);
      update();
      const auto &guest = copy.objects[g.id];
      check(guest.controlled() && distance(guest.p, guest.prev) < .001f && distance(guest.p, g.u.p) < .005f,
            "guest interpolation through the threshold");
      g.end();
    }
}

void economic() {
  for (bool own : {false, true}) {
    Pilot g;
    g.step(20);
    g.begin();
    auto &tree = g.w.objects[g.w.nearest(-1, g.u.p, Tree)];
    g.pose(tree.p + Point{0, -1.57f});
    int before = tree.amount;
    int stock = g.side.stock[1], pack = g.r().possessions[Resource::Wood];
    g.input(own ? drive::Personal : drive::Use, 0, -.19f, 20);
    check(g.u.load == 2 && tree.amount == before - 2, "physical gathering and depletion");
    check(g.r().agreement.personal() == own, "wrong ownership");
    g.input(0);
    check(g.u.order.task == Task::Deposit, "return order on partial load");
    g.mirror();
    auto &dest = g.w.objects[g.u.order.target];
    check(own ? dest.id == g.family().house : dest.id == g.side.base, "incorrect delivery address");
    g.input(drive::Use);
    check(g.u.load == 2, "remote deposit");
    if (own) {
      auto door = homeDoor(dest, g.w.config.slots[0].faction);
      g.pose(door + drive::forward(dest.angle) * 1.7f);
      g.input(drive::Use, battle::wrap(dest.angle + pi));
    } else {
      g.pose(dest.p + Point{0, -dest.radius() - .77f});
      g.input(drive::Use);
    }
    check(!g.u.load && !g.r().agreement.active() && !g.t.heldCoins && !g.t.heldMeals, "unsettled delivery");
    check(g.side.stock[1] == stock + (own ? 0 : 2) &&
              g.r().possessions[Resource::Wood] == pack + (own ? 2 : 0),
          "lost or duplicated wood");
    g.end();
  }
  Pilot g;
  g.step(20);
  g.begin();
  auto site = g.w.spawn(Wall, 0, {-14, -7}, false);
  g.pose({-14, -8.58f});
  g.input(drive::Use, 0, -.16f, 12);
  check(g.w.objects[site].built > 0 && g.w.objects[site].built <= 1440 && g.r().agreement.publicWork(),
        "build contract");
  g.input(drive::Use, pi, -.16f, 4);
  check(!g.r().agreement.active(), "worked while facing away");
  g.end();
}

void duel() {
  Pilot g;
  g.equip(Job::Watch);
  int hp = g.rival.hp;
  g.send({Verb::Direct, drive::Attack, g.id});
  g.input(0);
  check(g.u.stance == Stance::Quick && g.rival.hp == hp, "same tick tap or premature attack");
  g.input(0, 0, 0, contactTick(g.u) - 1);
  check(g.rival.hp == hp, "early sword contact");
  g.input(0);
  int normal = hp - g.rival.hp;
  check(normal > 0 && g.t.control.result == Result::Hit, "normal strike");
  g.input(0, 0, 0, 8);
  hp = g.rival.hp;
  g.input(drive::Attack, 0, 0, drive::heavyTicks + 1);
  check(g.rival.hp == hp && g.u.stance == Stance::WindUp, "hold committed attack before release");
  g.input(0);
  check(g.u.stance == Stance::Power, "heavy attack");
  g.input(0, 0, 0, contactTick(g.u));
  check(hp - g.rival.hp > normal && g.t.control.stamina < 800, "power attack cost or damage");
  g.mirror();

  Pilot q;
  q.equip(Job::Watch);
  hp = q.rival.hp;
  q.input(drive::Attack, pi);
  q.input(0, pi, 0, 17);
  check(q.rival.hp == hp, "hit behind the player");
  auto incoming = [&](int keys, float yaw) {
    q.input(keys, yaw);
    check(q.host.request(1, {Verb::Direct, drive::Attack, q.foe, {pi, 0}}).empty(), "opponent windup");
    q.input(keys, yaw);
    check(q.host.request(1, {Verb::Direct, 0, q.foe, {pi, 0}}).empty(), "opponent release");
    q.input(keys, yaw);
    int elapsed = contactTick(q.rival);
    q.input(keys, yaw, 0, elapsed);
  };
  int before = q.u.hp;
  incoming(drive::Guard, 0);
  check(q.u.hp > before - q.w.damage(q.rival, q.u) && q.t.control.result == Result::Block,
        "shield did not absorb hit");
  q.input(drive::Guard | drive::Attack);
  check(q.u.stance == Stance::Bash, "shield bash");
  q.input(0, 0, 0, 15);
  before = q.u.hp;
  incoming(drive::Guard, pi);
  check(q.u.hp == before - q.w.damage(q.rival, q.u), "rear attack blocked");
}

void parry(bool shield) {
  Pilot q;
  q.equip(Job::Watch, Resource::Sword, shield);
  const int hp = q.u.hp;
  check(q.host.request(1, {Verb::Direct, drive::Attack, q.foe, {pi, 0}}).empty(), "opponent winds up");
  q.input(0);
  check(q.host.request(1, {Verb::Direct, 0, q.foe, {pi, 0}}).empty(), "opponent strikes");
  q.input(0);
  q.input(0, 0, 0, contactTick(q.rival) - 2);
  q.input(drive::Guard, 0, 0, 2);
  check(q.t.control.result == Result::Parry && q.u.hp == hp && q.rival.checked && q.rival.delay >= 12 &&
            q.u.endurance < drive::full,
        "timed guard must stop and stagger");
  q.mirror();
  const int stamina = q.u.endurance, health = q.rival.hp;
  q.input(drive::Thrust);
  check(q.u.strike == battle::Strike::thrust && q.u.stance == Stance::Quick &&
        q.u.endurance == stamina - 35, "riposte did not use the opening");
  q.mirror();
  q.input(0, 0, 0, contactTick(q.u));
  check(q.rival.hp < health, "riposte missed a frontal opponent");
}

void directionalCuts() {
  Pilot g;
  g.equip(Job::Watch);
  for (auto side : {drive::Left, drive::Right}) {
    g.input(drive::Attack | side, pi);
    g.input(drive::Attack, pi, 0, 4);
    const auto cut = side == drive::Left ? battle::Strike::left : battle::Strike::right;
    const float release = float(g.w.tick + 1);
    const float before = raisedGuard(g.u, release);
    check(before > .1f && before < 1 && g.u.strike == cut, "no directional windup");
    g.input(0, pi);
    check(g.u.strike == cut && std::abs(raisedGuard(g.u, release) - before) < .00001f,
          "cut changed side at release");
    check(raisedGuard(g.u, release + contactTick(g.u)) == 0.f, "cut stayed overhead");
    g.mirror();
    g.input(0, pi, 0, actionTicks(g.u) + 2);
  }
  const int hp = g.rival.hp;
  g.input(drive::Attack, 0, 0, 7);
  g.input(drive::Attack | drive::Guard);
  check(g.u.stance == Stance::LetDown && g.u.preparation == 7, "feint did not lower sword");
  g.input(drive::Guard, 0, 0, drive::lowerTicks + 1);
  check(g.u.stance == Stance::Guard && g.rival.hp == hp, "feint hit or failed to guard");
  g.input(0);
  g.send({Verb::Direct, drive::Thrust, g.id});
  g.input(0);
  check(g.u.stance == Stance::Quick && g.u.strike == battle::Strike::thrust,
        "batched thrust tap was lost");
  g.mirror();
}

void equipment() {
  Pilot g;
  Object attacker = g.u, target = g.rival;
  attacker.kind = target.kind = Guard;
  attacker.p = {0, 1};
  target.p = {};
  target.angle = 0;
  attacker.arms = target.arms = {};
  check(g.w.armour(target) == 0 && g.w.power(attacker) == spec(Worker).attack,
        "a job title supplied arms or armour");
  attacker.arms.weapon = Resource::Sword;
  target.arms.weapon = Resource::Sword;
  const int sword = g.w.power(attacker);
  const float reach = g.w.range(attacker);
  check(sword > spec(Worker).attack, "sword made no difference");
  int previous = g.w.damage(attacker, target);
  for (auto coat : {Resource::HideCoat, Resource::Gambeson, Resource::Mail, Resource::Plate}) {
    target.arms.coat = coat;
    int hit = g.w.damage(attacker, target);
    check(hit < previous && hit > 0, "protective tier failed to reduce a strike");
    previous = hit;
  }
  target.arms.coat = Resource::Count;
  target.arms.shield = true;
  check(g.w.damage(attacker, target) < sword, "frontal shield failed");
  target.angle = pi;
  check(g.w.damage(attacker, target) == sword, "rear shield blocked a strike");
  attacker.arms.weapon = Resource::WarSpear;
  check(attacker.spear() && g.w.range(attacker) > reach && attacker.cooldown() == spec(Spear).cooldown,
        "spear reach or timing came from job title");
  attacker.arms.weapon = Resource::Bow;
  const int arrows = g.w.damage(attacker, target);
  target.angle = 0;
  check(attacker.bow() && g.w.range(attacker) > spec(Spear).reach &&
            g.w.damage(attacker, target) < arrows,
        "bow or directional shield response");
  attacker.kind = Worker;
  attacker.levy = true;
  attacker.arms.weapon = Resource::Sword;
  check(g.w.power(attacker) > spec(Worker).attack && g.w.power(attacker) < sword &&
            attacker.cooldown() > spec(Guard).cooldown,
        "civilian levy lost its sword or gained unpaid training");
}

void own(Pilot &g, Object &person, Resource item) {
  auto &t = const_cast<TownView &>(g.host.view(person.owner));
  auto &r = *t.find(person.id);
  ++r.possessions[item];
  check(g.host.request(person.owner, {Verb::Ordnance, int(Ordnance::Equip), int(item), {}, {person.id}}).empty() &&
            !r.possessions[item] && person.arms.has(item) && !r.equipped.loan(item),
        "personal equipment did not leave the correct pack");
}

Object &opponent(Pilot &g, float reach) {
  auto &people = g.host.view(1).adults;
  auto it = std::ranges::find_if(people, [&](const Resident &r) {
    return jobAllowed(Job::Watch, g.w.personSeed(r.id));
  });
  check(it != people.end(), "missing sparring partner");
  auto &other = g.w.objects[it->id];
  other.p = other.prev = other.anchor = {12, 12};
  other.angle = other.lastAngle = pi;
  g.pose(other.p - Point{0, reach});
  g.step(5);
  return other;
}

// Both participants are civilians using privately held goods. Compare
// the actual HP loss at contact with the public weapon and coat values.
void privateStrike(Resource item, Resource coat, int mitigation, bool guard = false, bool rear = false) {
  Pilot g;
  const bool bow = item == Resource::Bow;
  auto &v = opponent(g, bow ? 8.f : 1.28f);
  own(g, g.u, item);
  if (coat != Resource::Count)
    own(g, v, coat);
  if (guard) {
    own(g, v, Resource::Sword);
    own(g, v, Resource::Shield);
  }
  check(g.host.request(1, {Verb::Possess, 0, v.id}).empty(), "defender takeover");
  g.begin();
  const auto tick = [&](int attack) {
    check(g.host.request(1, {Verb::Direct, guard ? drive::Guard : 0, v.id, {rear ? 0.f : pi, 0}}).empty(),
          "defender stance");
    g.input(attack, 0, bow ? -.034f : 0.f);
  };
  auto technique = bow ? Bowman : item == Resource::Sword ? Guard : Spear;
  const int power = spec(technique).attack * 3 / 4;
  const int hp = v.hp;
  check(!g.u.levy && !g.u.armedThreat() && g.u.kind == Worker && g.u.attackKind() == technique &&
            g.w.power(g.u) == power && g.w.armour(v) == mitigation, "private combat technique");
  for (int i = 0; i < (bow ? drive::drawTicks : 1); ++i)
    tick(drive::Attack);
  check(g.u.armedThreat() && v.hp == hp, "silent wind-up or premature hit");
  tick(0);
  if (bow) {
    check(g.u.stance == Stance::Loose && g.w.missiles.size() == 1 && g.w.missiles[0].damage == power &&
              g.w.missiles[0].draw == 1 && g.host.view(1).watch.hostiles == 1, "private bow release");
    g.mirror();
    // The arrow must retain its launch force after its owner puts away
    // the bow, and check the actual victim's guard when it arrives.
    g.end();
    g.send({Verb::Ordnance, int(Ordnance::Stow), int(item), {}, {g.id}});
    check(g.r().possessions[item] == 1 && g.u.arms.empty(), "private bow not stowed");
    g.begin();
  } else
    check(g.u.stance == Stance::Quick && g.w.missiles.empty(), "melee attack launched an arrow");
  for (int i = 0; i < 12; ++i)
    tick(0);
  int expected = std::max(1, (bow ? int(std::lround(1.32f * power)) : power) - mitigation);
  if (guard && !rear)
    expected = int(std::lround(expected * (bow ? .02f : .22f)));
  check(hp - v.hp == expected, "wrong mitigation or shield facing at contact");
  g.mirror();
}

void visibleDraw() {
  Pilot g;
  int tower = g.w.spawn(Tower, 1, {17, 4});
  g.pose({12, 4});
  own(g, g.u, Resource::Bow);
  g.begin();
  auto &watch = g.host.view(1).watch;
  auto &sentry = g.w.objects[tower];
  g.input(0, 0, 0, 6);
  check(g.w.visible(1, g.u) && !watch.hostiles && !sentry.enemy, "a carried bow provoked the watch");
  g.input(drive::Attack, 0, 0, 6);
  check(watch.hostiles == 1 && sentry.enemy == g.id && g.w.missiles.empty(),
        "watch ignored a visible drawn bow");
  g.input(drive::Guard);
  g.input(0, 0, 0, drive::lowerTicks);
  check(!watch.hostiles && !sentry.enemy && g.w.missiles.empty(), "cancelled draw kept a hostile target");
  g.end();
  g.send({Verb::Ordnance, int(Ordnance::Stow), int(Resource::Bow), {}, {g.id}});
  g.send({Verb::AttackMove, 0, 0, {23, 4}, {g.id}});
  check(g.u.armedThreat() && !g.u.levy && g.u.arms.empty(), "unarmed assault bypassed watch");
}

void scheduledParry(bool direct, bool turn, bool stow) {
  Pilot g;
  auto &v = opponent(g, 1.28f);
  own(g, g.u, Resource::Sword);
  own(g, v, Resource::Sword);
  own(g, v, Resource::Shield);
  if (direct) {
    g.begin();
    g.input(drive::Attack);
    g.input(0);
  } else {
    g.send({Verb::Target, 0, v.id, {}, {g.id}});
    g.until([&] { return g.u.swing >= 0; }, 2);
  }
  // Another attack has already prompted a parry. It may only protect
  // the shield's actual arc, and only while the shield remains equipped.
  const int hp = v.hp;
  v.parrying = g.u.swing + contactTick(g.u);
  if (turn)
    v.angle = v.lastAngle = 0;
  if (stow)
    check(g.host.request(1, {Verb::Ordnance, int(Ordnance::Stow), int(Resource::Shield), {}, {v.id}}).empty(),
          "could not lower shield");
  const int expected = turn || stow ? g.w.power(g.u) : 0;
  g.step(v.parrying - g.w.tick);
  check(hp - v.hp == expected, "scheduled parry stopped a rear strike or survived without a shield");
}

void throwByHand(bool obstruction) {
  Pilot g;
  auto &r = const_cast<Resident &>(g.r());
  r.possessions[Resource::Pebble] = 2;
  g.send({Verb::FieldOrder, int(FieldOrder::Arm), int(FieldRole::Thrower), {}, {g.id}});
  g.until([&] { return g.u.stones == 2; }, 2);
  auto &v = opponent(g, 5.9f);
  const int wall = obstruction ? g.w.spawn(Wall, 1, g.u.p + Point{0, 3}) : 0;
  g.w.rebuild();
  check(g.host.request(1, {Verb::Possess, 0, v.id}).empty(), "target takeover");
  g.begin();
  g.input(drive::Attack, 0, 0, 4);
  g.input(drive::Guard);
  g.input(0, 0, 0, drive::lowerTicks);
  check(g.u.stance == Stance::Ready && g.u.stones == 2 && g.w.missiles.empty(), "feint spent a stone");
  for (int left : {1, 0}) {
    const int hp = v.hp;
    const float pitch = left ? .12f : 0.f;
    check(g.host.request(1, {Verb::Direct, 0, v.id, {pi, 0}}).empty(), "steady target");
    g.input(drive::Attack, 0, pitch, left ? 1 : drive::heavyTicks);
    g.input(0, 0, pitch);
    const int release = contactTick(g.u), duration = actionTicks(g.u);
    check(g.u.stance == Stance::Quick && g.u.strike == battle::Strike::overhead && release > 1,
          "stone skipped wind-through");
    g.input(0, 0, pitch, release - 1);
    check(!g.u.loosedStone && g.u.stones == left + 1 && g.w.missiles.empty(), "early stone release");
    g.input(0, 0, pitch);
    check(g.u.loosedStone && g.u.throwing() && g.u.stones == left && g.u.stone() == bool(left) &&
              g.w.missiles.size() == 1 && g.w.missiles[0].stone && g.w.missiles[0].damage == 6 &&
              g.w.missiles[0].target == 0 && v.hp == hp && actionTicks(g.u) == duration &&
              std::abs(actionPhase(g.u, float(g.w.tick)) - battle::contact) < .001f,
          "private shot, inventory and release frame diverged");
    g.mirror();
    g.input(0, 0, pitch, duration - release - 1);
    check(g.u.throwing() && g.u.loosedStone && g.u.swing >= 0, "last stone cut the follow-through short");
    g.input(0, 0, pitch, 7);
    check(g.u.stance == Stance::Ready && !g.u.loosedStone && g.w.missiles.empty() && g.w.shafts.empty(),
          "stone left an arrow or failed to recover");
    check(hp - v.hp == (wall ? 0 : left ? 5 : 6) && (!wall || g.w.objects[wall].hp == g.w.objects[wall].maxHp),
          "stone power, aim or cover");
    g.mirror();
  }
  check(g.u.bare() && !g.u.throwing() && !r.possessions[Resource::Pebble] && r.equipped.pieces.empty(),
        "empty pouch failed to return to bare hands");
  v.p = v.prev = v.anchor = g.u.p + Point{0, 1.08f};
  g.w.rebuild();
  const int hp = v.hp;
  g.input(drive::Attack);
  g.input(0);
  g.input(0, 0, 0, contactTick(g.u));
  check(hp - v.hp == spec(Worker).attack && g.w.missiles.empty(), "first punch after the last throw");
}

void truce() {
  for (auto post : {Job::Archer, Job::Watch}) {
    Pilot g;
    g.equip(post);
    const int hp = g.rival.hp;
    if (post == Job::Archer)
      g.rival.p = g.rival.prev = g.rival.anchor = g.u.p + Point{0, 8};
    g.input(drive::Attack, 0, -.034f, post == Job::Archer ? drive::drawTicks : 1);
    g.input(0, 0, -.034f);
    check(post == Job::Archer ? !g.w.missiles.empty() : striking(g.u.stance),
          "no attack in progress");
    Command proposal{Verb::Relations, int(Relations::FreeTrade), 1};
    proposal.rate = 1;
    g.send(proposal);
    check(g.w.enemy(0, 1), "one-sided proposal stopped a fight");
    proposal.target = 0;
    check(g.host.request(1, proposal).empty() && g.w.truce(0, 1) && !g.w.allied(0, 1),
          "accepted pact changed team or failed to suspend combat");
    g.input(0, 0, -.034f, 20);
    check(g.rival.hp == hp, "pending attack ignored a truce");
  }
}

void thrust() {
  Pilot g;
  g.equip(Job::Watch, Resource::WarSpear);
  const int hp = g.rival.hp;
  const auto reach = spec(Guard).reach + g.rival.radius() + .32f;
  g.rival.p = g.rival.prev = g.rival.anchor = g.u.p + Point{0, reach};
  g.input(drive::Attack);
  g.input(0);
  check(g.u.stance == Stance::Quick && g.u.strike == battle::Strike::thrust && !g.u.shield(),
        "spear must thrust with both hands");
  g.input(0, 0, 0, contactTick(g.u));
  check(g.rival.hp == hp - g.w.damage(g.u, g.rival), "spear could not reach past a sword");
  g.mirror();
}

void releaseWithLoad() {
  for (bool personal : {false, true}) {
    Pilot g;
    g.step(20);
    g.begin();
    auto &tree = g.w.objects[g.w.nearest(-1, g.u.p, Tree)];
    g.pose(tree.p + Point{0, -1.57f});
    int stock = g.side.stock[1], pack = g.r().possessions[Resource::Wood];
    g.input(personal ? drive::Personal : drive::Use, 0, -.19f, 20);
    const int load = g.u.load;
    check(load > 0, "load on release");
    g.end();
    check(g.u.load == load && g.r().agreement.personal() == personal && g.u.order.task == Task::Deposit,
          "control release changed agreement");
    g.until([&] { return !g.u.load; });
    check(g.r().possessions[Resource::Wood] == pack + (personal ? load : 0) &&
              g.side.stock[1] == stock + (personal ? 0 : load),
          "scheduled delivery changed owner");
  }
}

void partialDraw() {
  for (int held : {1, drive::minDraw - 1, drive::minDraw, drive::drawTicks / 2, drive::drawTicks + 1}) {
    Pilot g;
    g.equip(Job::Archer);
    g.input(drive::Attack, 0, 0, held);
    float raised = actionPhase(g.u, float(g.w.tick + 1));
    g.input(0);
    check(g.u.preparation == std::min(held, drive::drawTicks), "wrong draw recorded");
    g.mirror();
    if (held < drive::minDraw) {
      check(g.w.missiles.empty() && g.u.stance == Stance::LetDown, "short draw released arrow");
      check(std::abs(actionPhase(g.u, float(g.w.tick)) - raised) < .0001f, "let-down pose discontinuity");
      g.input(0, 0, 0, drive::lowerTicks);
      check(g.u.stance == Stance::Ready && !g.u.preparation, "let-down failed to reset");
    } else {
      check(g.u.stance == Stance::Loose && g.w.missiles.size() == 1 &&
                std::abs(g.w.missiles[0].draw * drive::drawTicks - g.u.preparation) < .0001f,
            "arrow impulse or draw");
    }
  }
}

void quickRelease() {
  Pilot g;
  g.equip(Job::Watch);
  for (int held = 1; held < drive::heavyTicks; held++) {
    g.input(drive::Attack, pi, 0, held);
    float raised = actionPhase(g.u, float(g.w.tick + 1));
    g.input(0, pi);
    check(g.u.stance == Stance::Quick && g.u.preparation == held, "early release");
    check(std::abs(actionPhase(g.u, float(g.w.tick)) - raised) < .0001f, "quick release pose reset");
    g.input(0, pi, 0, actionTicks(g.u) + 1);
  }
}

void rangePractice() {
  for (int lane : {-1, 0, 1}) {
    Pilot g;
    g.equip(Job::Archer);
    auto &yard = g.w.objects[g.w.nearest(0, g.u.p, Range)];
    yard.angle = pi + lane * .45f;
    const float face = practice::face;
    Point n = drive::forward(yard.angle);
    const float yaw = battle::wrap(yard.angle + pi);
    const float distance = 6.11f - face;
    const float offset = lane * practice::spacing + (lane < 0 ? .23f : 0.f);
    Point target = yard.p + n * face + right(n) * offset;
    g.pose(target + n * distance, yaw);
    const int before = yard.hp;
    const float y = battle::heightAt(yard.p.x, yard.p.z) + practice::centre;
    const float eye = battle::heightAt(g.u.p.x, g.u.p.z) + eyeHeight(g.u) - .065f;
    const float pitch = std::atan2(y - eye + 4.905f * sq(distance / 30.f), distance);
    g.input(drive::Attack, yaw, pitch, drive::drawTicks);
    g.input(0, yaw, pitch, 8);
    check(g.t.control.result == (lane < 0 ? Result::Target : Result::Bullseye), "wrong target ring");
    check(yard.hp == before && g.w.shafts.size() == 1, "target damage or lost shaft");
    auto &mark = g.w.shafts.back();
    check(mark.surface == yard.id && (target - mark.p).sq() < .0001f && std::abs(y - mark.height) < .018f,
          "shaft does not match swept contact");
    g.mirror();
    auto hidden = snapshot(g.w, g.host.view(1), 1);
    World copy(config(), [](World &world) { world.managed = true; });
    TownView ledger;
    wire::Reader read(hidden.data);
    receiveView(read, copy, ledger, 1);
    check(copy.shafts.empty(), "hidden range disclosed");
    g.end();
    g.step(EmbeddedArrow::life + tickRate + 1);
    check(g.w.shafts.empty(), "old shaft not retired");
  }
  Pilot g;
  g.equip(Job::Archer);
  g.input(drive::Attack, pi, -.79f, drive::drawTicks);
  g.input(0, pi, -.79f, 8);
  check(g.w.shafts.size() == 1 && !g.w.shafts.front().surface, "downward arrow missed ground");
  auto &a = g.w.shafts.front();
  check(std::abs(a.height - battle::heightAt(a.p.x, a.p.z)) < .009f, "arrow sunk into ground");
  g.mirror();
}

void archery() {
  for (int scenario = 0; scenario < 4; scenario++) {
    Pilot g;
    g.equip(Job::Archer);
    g.rival.p = g.rival.prev = g.rival.anchor = g.u.p + Point{0, 8};
    int wall = scenario == 1 ? g.w.spawn(Wall, 1, g.u.p + Point{0, 4}) : 0;
    int hp = g.rival.hp;
    float aim = scenario == 2 ? .64f : -.034f;
    g.input(drive::Attack, 0, aim, drive::drawTicks);
    check(g.w.missiles.empty() && g.u.stance == Stance::WindUp, "early release");
    g.input(scenario == 3 ? drive::Guard : 0, 0, aim);
    if (scenario == 3) {
      check(g.w.missiles.empty(), "cancelled arrow");
      continue;
    }
    check(g.w.missiles.size() == 1 && g.w.missiles[0].target == 0 && g.rival.hp == hp, "free flight");
    g.mirror();
    g.input(0, 0, aim, 15);
    check((g.rival.hp < hp) == (scenario == 0), "aim, pitch or cover");
    if (wall) {
      check(g.w.objects[wall].hp < g.w.objects[wall].maxHp, "wall did not intercept shaft");
      check(g.w.shafts.size() == 1 && g.w.shafts[0].surface == wall, "wall did not retain arrow");
      g.mirror();
    }
  }
}
} // namespace
int main() {
  authority();
  wakeUp();
  economic();
  releaseWithLoad();
  duel();
  parry(true);
  parry(false);
  directionalCuts();
  equipment();
  visibleDraw();
  throwByHand(false);
  throwByHand(true);
  for (auto item : {Resource::Sword, Resource::WarSpear, Resource::Bow}) {
    privateStrike(item, Resource::Count, 0);
    privateStrike(item, Resource::HideCoat, 1);
    privateStrike(item, Resource::Gambeson, 2);
    privateStrike(item, Resource::Mail, 4);
    privateStrike(item, Resource::Plate, 6);
    privateStrike(item, Resource::Mail, 4, true);
    privateStrike(item, Resource::Mail, 4, true, true);
  }
  for (bool direct : {false, true}) {
    scheduledParry(direct, false, false);
    scheduledParry(direct, true, false);
    scheduledParry(direct, false, true);
  }
  thrust();
  truce();
  quickRelease();
  partialDraw();
  rangePractice();
  archery();
  std::puts("Direct control passed. Ownership, host motion, pressure, costs, guard, bash, bow, cover and "
            "replication.");
}
