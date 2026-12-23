#include "parting.hpp"
#include "play/first_person.hpp"
#include "terrain.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <thread>

using namespace battle;
using namespace battle::rts;
using namespace std::chrono_literals;

namespace {
enum class Scenario { Melee, Bow, Shield, Death };
constexpr int march = 855 * tickRate;
void check(bool ok, const char *why) {
  if (!ok) {
    std::fprintf(stderr, "Encounter failed: %s\n", why);
    std::exit(1);
  }
}

// Start from the normal founding families. The council must pay for a
// post, recruit a volunteer and supply the kit before ordering a march.
struct Patrol {
  int resident = 0;
  bool ordered = false;
  void update(Session &s, Kind role, bool shield = false) {
    const auto *town = s.ledger();
    if (resident || !town || town->adults.empty())
      return;
    if (!ordered) {
      const bool ranged = role == Kind::Bowman;
      s.command({Verb::WatchPlan, int(ranged ? WatchRule::Archers : WatchRule::Guards), 1});
      s.command({Verb::Pledge, int(ranged ? Job::Archer : Job::Watch), 2});
      if (shield)
        s.command({Verb::Reserve, int(Resource::Shield), 5});
      s.command({Verb::Reserve, int(ranged ? Resource::Bow : Resource::Sword), 3});
      s.command({Verb::Reserve, int(Resource::Wood), 155});
      ordered = true;
    }
    const auto &w = *s.world;
    if (w.tick < march)
      return;
    for (const auto &r : town->adults) {
      const auto &u = w.objects[r.id];
      if (u.kind != role || !u.active() || (shield && !u.shield()))
        continue;
      check(u.bow() == (role == Kind::Bowman) && r.equipped.pieces == u.arms, "wrong weapon on duty");
      resident = u.id;
      s.command({Verb::AttackMove, 0, 0, {s.local ? -14.f : 14.f, -16.f}, {resident}});
      return;
    }
    check(w.tick < march + 10 * tickRate, "no volunteer available");
  }
};

// A scripted guest drives the same controller as the game. The only
// information it can use is the view and feedback sent to its own seat.
struct Pilot {
  Scenario scenario;
  Screen view;
  FirstPerson camera;
  int enemy = 0, buttons = 0, swings = 0, feedback = -1;
  int hits = 0, parries = 0, blocks = 0, flights = 0;
  int previous = -1, returned = 0, pressed = 0;
  bool requested = false, active = false, killed = false, leaving = false;
  Pilot(Session &s, Scenario mode) : scenario(mode), camera(s, view) { camera.configure(nullptr, true); }
  void press(int keys) {
    auto key = [&](int mask, Signal down, Signal up, int code) {
      if ((keys ^ buttons) & mask)
        check(camera.input({keys & mask ? down : up, code, {}}), "input ignored");
    };
    key(drive::Forward, Signal::KeyDown, Signal::KeyUp, 'W');
    key(drive::Back, Signal::KeyDown, Signal::KeyUp, 'S');
    key(drive::Guard, Signal::RightDown, Signal::RightUp, 0);
    key(drive::Attack, Signal::LeftDown, Signal::LeftUp, 0);
    buttons = keys;
  }
  int fight(const Object &u, const Object &v, int tick) {
    const float range = distance(u.p, v.p);
    auto aim = v.p - u.p;
    float pitch = -.217f;
    int keys = 0;
    switch (scenario) {
    case Scenario::Death:
      if (range > 1.32f)
        keys = drive::Forward;
      break;
    case Scenario::Shield:
      keys = drive::Guard;
      if (range > 8)
        keys |= drive::Forward;
      break;
    case Scenario::Bow: {
      // Lead the running guard and compensate for gravity using the
      // last two public positions. No target ID is sent with a shot.
      const float time = range / 30.f;
      aim = aim + (v.p - v.prev) * (time * tickRate);
      const float rise = heightAt(v.p.x, v.p.z) + 1.15f - (heightAt(u.p.x, u.p.z) + eyeHeight(u) - .065f);
      pitch = std::atan2(rise + 4.905f * time * time, range);
      if (range > 13.6f)
        keys = drive::Forward;
      if (range < 10.f)
        keys = drive::Back;
      if (u.stance == Stance::Ready ||
          (u.stance == Stance::WindUp && tick - u.stanceSince < drive::drawTicks))
        keys |= drive::Attack;
      break;
    }
    case Scenario::Melee: {
      if (range > 1.23f)
        keys = drive::Forward;
      const int until = v.swing + contactTick(v) - tick;
      if (!parries) {
        if (v.swing >= 0 && until <= 3 && until >= 0)
          keys |= drive::Guard;
      } else if (!blocks) {
        if (v.swing >= 0 && !v.checked)
          keys |= drive::Guard;
      } else if (u.stance == Stance::WindUp) {
        if (swings % 3 == 2 && tick - u.stanceSince < drive::heavyTicks)
          keys |= drive::Attack;
      } else if (!striking(u.stance) && range < 1.65f) {
        if (!(buttons & drive::Attack)) {
          ++swings;
          pressed = tick;
          keys |= drive::Attack;
        } else if (swings % 3 == 2 && tick - pressed < 5) // The wind-up may take a few ticks to show.
          keys |= drive::Attack;
      }
      break;
    }
    }
    camera.look(std::atan2(aim.x, aim.z), pitch);
    return keys;
  }
  void update(Session &s, int id) {
    if (!id || returned || s.world->tick == previous)
      return;
    const auto &w = *s.world;
    previous = w.tick;
    const auto &u = w.objects[id];
    if (!requested) {
      if (u.p.x > 27)
        return;
      camera.request(id);
      requested = true;
      return;
    }
    const auto &control = s.ledger()->control;
    if (!control.resident) {
      camera.update(tickSeconds);
      if (active) {
        returned = w.tick;
        check(!camera.active() && !u.controlled(), "stuck in first person");
      }
      return;
    }
    active = true;
    check(control.resident == id && u.controlled(), "wrong resident");
    if (control.feedback != feedback) {
      feedback = control.feedback;
      if (control.result == Result::Parry)
        ++parries;
      if (control.result == Result::Block)
        ++blocks;
      if (control.result == Result::Kill)
        killed = true;
      if (control.result == Result::Hit || control.result == Result::Kill)
        ++hits;
    }
    if (leaving) {
      // The view is back in town at once. The host's answer may take a few ticks to arrive.
      check(!camera.update(tickSeconds), "first person went on");
      return;
    }
    if (!enemy) {
      const auto role = scenario == Scenario::Shield ? Kind::Bowman : Kind::Guard;
      for (int i : w.actors) {
        const auto &v = w.objects[i];
        if (v.owner == 0 && v.kind == role && v.active()) {
          enemy = i;
          break;
        }
      }
    }
    for (const auto &m : w.missiles)
      if (m.from == id && m.draw > 0) {
        check(!m.damage && !m.target, "private hit data in flight");
        ++flights;
      }
    int keys = 0;
    if (!enemy) {
      const auto aim = Point{9, -15} - u.p;
      camera.look(std::atan2(aim.x, aim.z), -.10f);
      keys = drive::Forward;
    } else if (w.valid(enemy))
      keys = fight(u, w.objects[enemy], w.tick);
    check(camera.update(tickSeconds), "camera disengaged");
    press(keys);
    if (killed || (scenario == Scenario::Shield && blocks >= 2) || (scenario == Scenario::Bow && hits >= 2)) {
      check(camera.input({Signal::KeyDown, 'V', {}}), "return to town ignored");
      leaving = true;
    }
  }
};

// The host counts actual changes in health and stamina independently of the
// guest's messages. In particular the lethal hit removes a visible target.
struct Report {
  int guestHP = 0, opponentHP = 0, hits = 0, moving = 0, quick = 0, power = 0;
  int parries = 0, blocks = 0, shots = 0, incoming = 0, returned = 0;
  bool active = false;
  int id = 0;
  void update(const Session &host, int foe) {
    if (!foe)
      return;
    const auto &w = *host.world;
    if (!id) {
      for (int i : w.actors)
        if (w.objects[i].owner == 1 && w.objects[i].controlled()) {
          id = i;
          break;
        }
      if (!id)
        return;
    }
    const auto &u = w.objects[id];
    const auto &v = w.objects[foe];
    check(!host.ledger()->control.resident && !v.controlled(), "guest took the opponent");
    if (!u.controlled()) {
      if (active)
        ++returned;
      guestHP = u.hp;
      return;
    }
    check(!returned && u.owner == 1 && v.owner == 0, "invalid possession");
    for (const auto &m : w.missiles) {
      if (m.start != w.tick)
        continue;
      if (m.from == foe && !m.tower && m.target == id)
        ++incoming;
      if (m.from == id) {
        check(!m.target && m.draw > .99f, "automatic target or partial draw");
        ++shots;
      }
    }
    if (active && v.hp < opponentHP) {
      ++hits;
      if (distance(v.prev, v.p) > .02f)
        ++moving;
      if (u.stance == Stance::Quick)
        ++quick;
      if (u.stance == Stance::Power)
        ++power;
    }
    if (active && u.stance == Stance::Guard) {
      if (u.parrying == w.tick && v.checked && u.hp == guestHP)
        ++parries;
      if (u.hp < guestHP && guestHP - u.hp < w.damage(v, u))
        ++blocks;
    }
    active = true;
    guestHP = u.hp;
    opponentHP = v.hp;
  }
};

void verifyHost(const Session &host, const Report &r, int foe, Scenario scenario) {
  check(r.returned > 0, "resident was never released");
  const auto &u = host.world->objects[r.id];
  const auto &v = host.world->objects[foe];
  std::printf("Host tick %d. Guest %d/%d HP, enemy %d/%d HP. Hits %d, moving %d, quick %d, power %d. "
              "Parries %d, blocks %d, arrows out %d in %d.\n",
              host.world->tick, u.hp, u.maxHp, v.hp, v.maxHp, r.hits, r.moving, r.quick, r.power, r.parries,
              r.blocks, r.shots, r.incoming);
  check(!u.controlled(), "host retained control");
  switch (scenario) {
  case Scenario::Melee:
    check(r.parries && r.blocks && r.quick && r.power, "missing melee action");
    check(u.alive() && !v.alive() && u.kills == 1 && !host.ledger()->find(foe), "missing melee kill");
    break;
  case Scenario::Bow:
    check(r.shots >= 2 && r.moving >= 2 && v.hp < v.maxHp, "free shots failed to hit a moving guard");
    break;
  case Scenario::Shield:
    check(r.incoming >= 2 && u.hp == u.maxHp && u.endurance < drive::full, "arrows bypassed guard");
    break;
  case Scenario::Death:
    check(!u.alive() && v.kills == 1, "enemy kill not credited");
    break;
  }
}
void verifyGuest(const Session &guest, const Pilot &p, int id) {
  check(p.returned && p.enemy && !guest.ledger()->control.resident, "encounter did not finish");
  check(guest.verified == unsigned(guest.world->tick + 1), "missing snapshot");
  std::printf("Guest received %u snapshots, %d hits, %d parries, %d blocks.\n", guest.verified, p.hits,
              p.parries, p.blocks);
  switch (p.scenario) {
  case Scenario::Melee:
    check(p.killed && p.blocks && p.parries, "guest missed kill, block or parry feedback");
    break;
  case Scenario::Bow:
    check(p.flights && p.hits >= 2, "guest missed flights or hits");
    break;
  case Scenario::Shield:
    check(p.blocks >= 2, "guest missed a blocked arrow");
    break;
  case Scenario::Death:
    check(!guest.world->valid(id) && !guest.ledger()->find(id), "fallen resident still on the roll");
    // Losing the last pair of eyes on the battlefield hides the survivor.
    check(!guest.world->valid(p.enemy), "enemy leaked through fog after death");
    break;
  }
}

void compare(const Session &host, const Session &guest, const Report &r, const Pilot &p, int id, int foe) {
  check(p.enemy == foe && id == r.id, "different combatants");
  check(host.world->tick == guest.world->tick && r.hits == p.hits, "guest disagrees on hits or tick");
  const auto &v = host.world->objects[foe];
  check(guest.world->objects[id].hp == host.world->objects[id].hp, "resident health mismatch");
  if (host.world->sight[guest.local].at(v.p) == 2)
    check(guest.world->objects[foe].hp == v.hp, "visible opponent health mismatch");
  else
    check(!guest.world->valid(foe), "hidden opponent still visible");
}
} // namespace

int main(int argc, char **argv) {
  const std::string_view name = argc > 1 ? argv[1] : "melee";
  Scenario scenario = Scenario::Melee;
  if (name == "bow")
    scenario = Scenario::Bow;
  else if (name == "shield")
    scenario = Scenario::Shield;
  else if (name == "death")
    scenario = Scenario::Death;
  else
    check(name == "melee", "unknown scenario");
  const bool both = argc <= 2;
  check(both ||
            (argc == 4 && (std::string_view(argv[2]) == "host" || std::string_view(argv[2]) == "guest")),
        "usage: test_encounter [melee|bow|shield|death] [host 0 | guest PORT]");
  const bool server = both || std::string_view(argv[2]) == "host";
  const bool client = both || !server;
  Session host, guest;
  if (server) {
    check(host.host(0, true), "listen");
    host.settings.slots[1].seat = Seat::Open;
    std::printf("LISTENING %d\n", host.port());
    std::fflush(stdout);
  }
  if (client) {
    const int port = both ? host.port() : std::atoi(argv[3]);
    check(guest.join("127.0.0.1:" + std::to_string(port), "Duelist", Faction::Medieval), "connect");
  }
  Patrol field, army;
  Pilot pilot(guest, scenario);
  Report report;
  bool ready = false;
  const auto timeout = std::chrono::steady_clock::now() + 60s;
  while (std::chrono::steady_clock::now() < timeout) {
    if (server) {
      host.update(host.world && !host.crowded() ? 1. / tickRate : 0.);
      check(host.online(), "lost host");
      const auto &seat = host.settings.slots[1];
      if (!host.world && seat.seat == Seat::Human && seat.ready)
        check(host.start(), "start");
      if (host.world) {
        check(seat.seat == Seat::Human, "guest dropped");
        field.update(host, scenario == Scenario::Shield ? Kind::Bowman : Kind::Guard);
        report.update(host, field.resident);
        check(host.world->tick < march + 75 * tickRate, "host encounter timed out");
      }
    }
    if (client) {
      guest.update(0.);
      check(guest.online(), "lost guest");
      if (!ready && guest.mode == Mode::Guest) {
        auto profile = guest.settings.slots[guest.local];
        profile.ready = true;
        guest.ready(profile);
        ready = true;
      }
      // In a paired run consume all TCP fragments before fast-forwarding.
      while (both && host.world && guest.verified != unsigned(host.world->tick + 1)) {
        check(guest.online() && std::chrono::steady_clock::now() < timeout, "guest stalled");
        host.update(0.);
        guest.update(0.);
      }
      army.update(guest, scenario == Scenario::Bow ? Kind::Bowman : Kind::Guard,
                  scenario == Scenario::Shield || scenario == Scenario::Melee);
      pilot.update(guest, army.resident);
    }
    if ((!server || report.returned >= 5) &&
        (!client || (pilot.returned && guest.world->tick >= pilot.returned + 4))) {
      if (server)
        verifyHost(host, report, field.resident, scenario);
      if (client)
        verifyGuest(guest, pilot, army.resident);
      if (both)
        compare(host, guest, report, pilot, army.resident, field.resident);
      else if (server)
        outlastGuest(host);
      return 0;
    }
    if ((server && !host.world) || (client && !guest.world))
      std::this_thread::sleep_for(1ms);
    else if (!both && server && host.world->tick >= march)
      std::this_thread::sleep_for(10ms);
    else if (!both && server && host.world->tick % 24 == 0)
      std::this_thread::sleep_for(1ms);
    else if (!both)
      std::this_thread::yield();
  }
  check(false, "network timed out");
}
