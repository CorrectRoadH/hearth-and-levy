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
    check(ledger.control == t.control && u.stance == remote.stance && u.swing == remote.swing &&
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
      check(w.missiles[0].draw == copy.missiles[0].draw &&
                w.missiles[0].endHeight == copy.missiles[0].endHeight,
            "free arrow replication");
  }
  void equip(Job job) {
    spawn(Forge, {0, -9});
    spawn(job == Job::Archer ? Range : Barracks, {-9, -6});
    side.ore = 4;
    set(Job::Smith);
    until([&] { return t.armour == 1; });
    set(job);
    until([&] { return u.kind == (job == Job::Archer ? Bowman : Guard); });
    check(!t.armour && side.population == 4, "training must use a real resident and kit");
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

void parry() {
  Pilot q;
  q.equip(Job::Watch);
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
  parry();
  quickRelease();
  partialDraw();
  rangePractice();
  archery();
  std::puts("Direct control passed. Ownership, host motion, pressure, costs, guard, bash, bow, cover and "
            "replication.");
}
