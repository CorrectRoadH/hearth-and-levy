#include "frontier_fixture.hpp"
#include <chrono>
#include <cstdio>
#include <memory>
using namespace frontier_test;

namespace {
void inspect(int count, uint32_t seed) {
  auto options = frontier(count, seed);
  World w(options, Community::found), repeat(options, Community::found);
  Community host(w), replay(repeat);
  check(w.digest() == repeat.digest(), "nondeterministic Frontier layout");
  for (const auto &a : w.objects) {
    if (!a.id)
      continue;
    check(clampToMap(a.p, a.radius()) == a.p, "outside map");
    for (int id = a.id + 1; id < int(w.objects.size()); ++id) {
      const auto &b = w.objects[id];
      check((a.p - b.p).sq() >= sq(a.radius() + b.radius()), "overlapping Frontier starts");
    }
  }
  std::array<int, 2> woodland{};
  for (int i = 0; i < count; ++i) {
    const auto &t = host.view(i);
    const auto &side = w.sides[i];
    woodland[i % 2] += side.stock[1] > 200;
    check(t.adults.size() == 64 && t.families.size() == 32 && t.homes.size() == 32 &&
              w.count(i, Worker) == 64,
          "founding households");
    check(w.count(i, Forge) && w.count(i, Barracks) && w.count(i, Range) && w.count(i, Market) &&
              w.count(i, Farm),
          "missing workplace");
    check(snapshot(w, t, i).data == snapshot(repeat, replay.view(i), i).data,
          "nondeterministic town ledger");
    Route route;
    for (const auto &r : t.adults) {
      const auto &u = w.objects[r.id];
      const auto &family = t.families[r.family];
      auto *home = t.chest(family.house);
      check(home && home->family == family.id && w.objects[family.house].owner == i, "homeless founder");
      check(w.nav.clear(u.p) && w.nav.find(u.p, side.capital, route), "resident trapped on spawn");
    }
  }
  if (count == 4) {
    check(woodland[0] == 1 && woodland[1] == 1, "four-seat resource distribution");
    for (int tick = 0; tick < 10 * tickRate; ++tick) {
      host.step();
      replay.step();
    }
    check(w.digest() == repeat.digest(), "diverged after ten simulated seconds");
    for (int i = 0; i < count; ++i)
      check(snapshot(w, host.view(i), i).data == snapshot(repeat, replay.view(i), i).data,
            "diverged private town state");
  }
}

void battleTest(uint32_t seed) {
  auto start = std::chrono::steady_clock::now();
  auto options = frontier(4, seed);
  World w(options, Community::found);
  Community host(w);
  std::array<Service, players> service;
  Guest observer(options);
  std::array<Inventory, players> opening{};
  for (int i = 0; i < players; ++i) {
    opening[i] = articles(w, host.view(i));
    enlist(host, i);
  }
  for (int n = 0; n < 300 * tickRate; n++) {
    host.step();
    for (int i = 0; i < players; ++i)
      service[i].inspect(w, host.view(i));
    if (w.tick % (10 * tickRate) == 0)
      observer.verify(w, host.view(1), 1);
  }
  std::array<Command, players> force;
  int sent = 0, forged = 0;
  for (int i = 0; i < players; i++) {
    const auto &t = host.view(i);
    const auto &side = w.sides[i];
    const auto &evidence = service[i];
    auto watch = t.watchReport(w, i);
    const auto ready = articles(w, t);
    check(watch.soldiers() > opening[i][Resource::Sword] && evidence.forged && evidence.paid,
          "no forged and paid reinforcements");
    for (auto item : militaryGoods)
      check(ready[item] == opening[i][item] + evidence.made[item] + evidence.netImports[item],
            "stock differs from issued, reserved, traded and forged articles");
    check(side.trips > 0 && t.harvests > 0 && t.mealsCooked > 0, "trade, farming or cooking stalled");
    check(!t.war.declarations, "consulting council attacked on its own");
    forged += evidence.forged;
    auto &group = force[i];
    group.verb = Verb::Go;
    group.p = {i % 2 ? 14.f : -14.f, i < 2 ? -6.f : 6.f};
    int guards = 0, bows = 0;
    for (auto &r : t.adults) {
      const auto &u = w.objects[r.id];
      if (!military(u.kind) || !u.active() || r.visit.active() || r.unpaidSince)
        continue;
      if ((u.kind == Guard || u.kind == Spear) && guards < 12)
        ++guards;
      else if (u.kind == Bowman && bows < 6)
        ++bows;
      else
        continue;
      group.ids.push_back(r.id);
    }
    check(guards >= 10 && bows >= 4 && watch.soldiers() > int(group.ids.size()),
          "mixed force with home reserve");
    sent += int(group.ids.size());
    issue(host, i, group);
  }
  for (int n = 0; n < 22 * tickRate; ++n)
    host.step();
  for (int i = 0; i < players; ++i) {
    force[i].verb = Verb::AttackMove;
    force[i].p.x *= -1;
    issue(host, i, force[i]);
  }
  bool melee = false;
  int arrows = 0, peak = 0;
  for (int n = 0; n < 48 * tickRate; n++) {
    host.step();
    if (w.tick % tickRate == 0)
      observer.verify(w, host.view(1), 1);
    for (auto &m : w.missiles)
      if (!m.tower)
        arrows |= 1 << m.owner;
    int engaged = 0;
    for (auto &group : force)
      for (auto id : group.ids) {
        const auto &u = w.objects[id];
        if (!u.enemy || !u.alive())
          continue;
        ++engaged;
        check(w.enemy(u.owner, w.objects[u.enemy].owner), "attack on allied formation");
        melee |= (u.kind == Guard || u.kind == Spear) && u.swing >= 0;
      }
    peak = std::max(peak, engaged);
  }
  int casualties = 0;
  for (int i = 0; i < players; ++i) {
    const auto &t = host.view(i);
    check(w.sides[i].population == int(t.adults.size()) && !t.adults.empty(),
          "town lost population tracking");
    for (int id : force[i].ids)
      if (!w.valid(id)) {
        ++casualties;
        check(!t.find(id), "dead soldier remained employed");
      }
  }
  check(melee && arrows == (1 << players) - 1 && peak >= 30 && casualties >= 10,
        "battle contact, archery or casualties");
  std::printf("Frontier seed %u  %d kits forged  %d marched  %d engaged  %d casualties  %.2f s real\n",
              seed, forged, sent, peak, casualties,
              std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
}

// Optional sustained run: test_frontier --long [seed [seconds]]. Give each
// council the same defence budget and delegate every decision to declare
// war. Sample each private view once per second. No scripted attack orders,
// artificial shortages, extra supplies or units are injected during play.
void sustain(uint32_t seed, int seconds) {
  auto options = frontier(4, seed);
  World w(options, Community::found);
  Community host(w);
  std::array<Service, players> service;
  std::array<std::unique_ptr<Guest>, players> observers;
  std::array<int, players> peak{}, recovered{}, lastDelivery{}, declarations{}, currentHunger{},
      worstHunger{};
  std::array<WarStage, players> previous{};
  std::array<int, int(WarOutcome::Count)> outcomes{};
  for (int i = 0; i < players; ++i) {
    enlist(host, i);
    issue(host, i, {Verb::War, int(WarOrder::Delegate)});
    observers[i] = std::make_unique<Guest>(options);
  }
  for (int tick = 1; tick <= seconds * tickRate && !w.finished(); tick++) {
    host.step();
    for (int i = 0; i < players; ++i) {
      auto &t = host.view(i);
      const auto &side = w.sides[i];
      service[i].inspect(w, t);
      if (tick % tickRate)
        continue;
      int missing = int(std::ranges::count_if(t.families, [](const Family &f) { return f.hunger > 0; }));
      currentHunger[i] = 2 * missing > int(t.families.size()) ? currentHunger[i] + 1 : 0;
      worstHunger[i] = std::max(worstHunger[i], currentHunger[i]);
      if (t.war.stage == WarStage::Recover && previous[i] != WarStage::Recover &&
          t.war.sent >= WarCouncil::minimumForce)
        ++outcomes[int(t.war.outcome)];
      previous[i] = t.war.stage;
      recovered[i] += std::max(0, t.war.delivered - lastDelivery[i]);
      lastDelivery[i] = t.war.delivered;
      if (t.war.declarations > declarations[i]) {
        auto *demand = t.war.cause();
        check(t.war.declared() && demand && demand->majority(int(t.families.size())),
              "campaign lacks majority");
        if (!declarations[i]) {
          auto good = name(t.war.reason);
          std::printf("t=%d P%d declares on P%d over %.*s  %d short  %d/%zu in favour  %d mobilised\n",
                      tick / tickRate, i, t.war.rival, int(good.size()), good.data(), demand->shortage(),
                      demand->support, t.families.size(), t.war.sent);
        }
        declarations[i] = t.war.declarations;
      }
      observers[i]->verify(w, t, i);
      check(std::ranges::all_of(side.stock, [](int count) { return count >= 0; }) && side.ore >= 0 &&
                std::ranges::all_of(militaryGoods, [&](auto g) { return t.armoury[g] >= 0; }),
            "negative Frontier inventory");
      check(int(t.adults.size()) == side.population, "Frontier payroll and population disagree");
      if (t.war.declared()) {
        check(w.enemy(i, t.war.rival) && w.sight[i].at(t.war.objective) > 0,
              "allied or unknown war target");
        peak[i] = std::max(peak[i], t.war.sent);
      }
    }
  }
  std::printf("Frontier seed %u  %d simulated seconds\n", seed, w.tick / tickRate);
  auto tally = [&](WarOutcome o) { return outcomes[int(o)]; };
  std::printf("Outcomes captured=%d treaty=%d empty=%d losses=%d withdrew=%d alarm=%d relief=%d timeout=%d "
              "majorityHungerMax=%d\n",
              tally(WarOutcome::Captured), tally(WarOutcome::Treaty), tally(WarOutcome::Empty),
              tally(WarOutcome::Losses), tally(WarOutcome::Outnumbered), tally(WarOutcome::Alarm),
              tally(WarOutcome::Relieved), tally(WarOutcome::Timeout), std::ranges::max(worstHunger));
  for (int i = 0; i < players; ++i) {
    auto &t = host.view(i);
    auto &s = service[i];
    int hungry = int(std::ranges::count_if(t.families, [](const Family &f) { return f.hunger > 0; }));
    std::printf(
        "P%d  %zu adults  %d/%zu homes hungry  %d kits forged  %d ore  %d timber used for kits and bows  "
        "%d declarations  %d largest force  %d goods returned  %d kills  %zu peak view bytes\n",
        i, t.adults.size(), hungry, t.families.size(), s.forged, s.ore, s.timber, t.war.declarations,
        peak[i], recovered[i], w.sides[i].slain, observers[i]->peak);
  }
}

} // namespace
int main(int argc, char **argv) try {
  if (argc > 1) {
    check(argc <= 4 && std::string_view(argv[1]) == "--long", "test_frontier --long [seed [seconds]]");
    auto seconds = argc == 4 ? number(argv[3]) : 1800u;
    check(seconds > 0 && seconds <= 21600, "choose 1 to 21600 simulated seconds");
    sustain(argc >= 3 ? number(argv[2]) : 913u, int(seconds));
    return 0;
  }
  for (int n : {2, 3, 4})
    for (uint32_t seed : {0u, 4u, 913u, 914u, 65535u, 0xffffffffu})
      inspect(n, seed);
  for (uint32_t seed : {913u, 914u})
    battleTest(seed);
} catch (const std::exception &e) {
  std::fprintf(stderr, "Frontier failed. %s\n", e.what());
  return 1;
}
