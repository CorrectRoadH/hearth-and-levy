#include "frontier_fixture.hpp"
#include <cstdio>

using namespace frontier_test;
using battle::Point;

namespace {
constexpr int files = 17, ranks = 6, strength = files * ranks;

// 17 by 6 matches the natural footprint of a 102-person Line order.
// Both fronts advance on clear ground. No static walls or town fire.
void layout(World &w) {
  w.managed = true;
  for (int seat = 0; seat < players; ++seat) {
    auto &side = w.sides[seat];
    if (seat >= 2) {
      side.defeated = 0;
      continue;
    }
    side.capital = {seat ? 52.f : -52.f, 0};
    side.base = w.spawn(Town, seat, side.capital);
    side.stock = {1000, 0, 0, 1000};
  }
}

struct Record {
  int target = 0, previous = 0, switched = 0;
  int swing = -1, aimed = 0;
  float phase = 0, turn = 0;
};

struct Clash {
  bool advanced[2]{};
  int losses[2]{};
  int firstHit = 0, wounds = 0, quiet = 0, longest = 0, peak = 0;
  int starts = 0, contacts = 0, cancelled = 0, switches = 0, reversals = 0;
  int crossings = 0, crowded = 0, severe = 0, longestOverlap = 0;
  int tight = 0, allyCrossings = 0, turns = 0, planted = 0;
  float closest = 1e9f, closestAlly = 1e9f, slide = 0, worstSlide = 0, left = 0, right = 0;
  std::vector<Record> records;
  std::vector<int> overlap;

  void observe(const World &w, const std::vector<int> &army) {
    int pressure = 0, engaged = 0;
    bool damage = false;
    for (int id : army) {
      const auto &u = w.objects[id];
      losses[u.owner] += u.killed == w.tick;
      if (u.hurt == w.tick) {
        if (!firstHit)
          firstHit = w.tick;
        ++wounds;
        damage = true;
      }
      if (!u.active())
        continue;
      check(std::isfinite(u.p.x) && std::isfinite(u.p.z), "invalid troop position");
      if (u.owner ? u.p.x < 4 : u.p.x > -4)
        advanced[u.owner] = true;
      engaged += u.enemy != 0;
      auto &r = records[id];
      if (u.enemy != r.target) {
        switches += w.valid(r.target);
        reversals += u.enemy && u.enemy == r.previous && w.tick - r.switched <= tickRate / 2;
        r.turn = 0;
        r.previous = r.target;
        r.target = u.enemy;
        r.switched = w.tick;
      }
      // Count an interrupted draw or wind-up only if the original opponent
      // still lives. Reassigning a dead target is expected in a crowded line.
      if (u.swing != r.swing) {
        cancelled += r.swing >= 0 && w.tick - r.swing <= contactTick(u) && w.valid(r.aimed);
        if (u.swing >= 0) {
          check(u.swing == w.tick && u.enemy, "started a swing without an opponent");
          ++starts;
        }
        r.swing = u.swing;
        r.aimed = u.enemy;
        r.phase = r.turn = 0;
      }
      if (u.swing >= 0) {
        float phase = actionPhase(u, float(w.tick));
        check(phase >= r.phase && phase <= 1.f, "mid-swing animation rewound");
        r.phase = phase;
        int offset = w.tick - u.swing - contactTick(u);
        contacts += offset == 0;
        float turn = battle::wrap(u.angle - u.lastAngle);
        turns += turn * r.turn < -.04f;
        r.turn = turn;
        if (std::abs(offset) <= 2) {
          // A planted strike should not slide sideways with queue pressure.
          Point across{std::cos(u.angle), -std::sin(u.angle)};
          float slip = std::abs(dot(across, u.p - u.prev));
          ++planted;
          slide += slip;
          worstSlide = std::max(slip, worstSlide);
        }
      }
      if (firstHit && w.tick == firstHit + 3 * tickRate) {
        left = std::min(left, u.p.z);
        right = std::max(right, u.p.z);
      }
      for (int other : army) {
        if (other >= id)
          break;
        const auto &v = w.objects[other];
        if (!v.active())
          continue;
        const auto d = u.p - v.p;
        const float d2 = d.sq();
        tight += d2 < sq(.6f);
        // Count real pass-through, not lateral movement around the flank.
        const auto before = u.prev - v.prev;
        if (dot(d, before) < 0) {
          const auto step = d - before;
          const auto t = std::clamp(-dot(before, step) / step.sq(), 0.f, 1.f);
          if ((before + step * t).sq() < sq(.2f))
            ++(u.owner == v.owner ? allyCrossings : crossings);
        }
        if (u.owner == v.owner) {
          closestAlly = std::min(closestAlly, d2);
          continue;
        }
        closest = std::min(closest, d2);
        pressure += d2 < sq(2.f);
        const float width = u.radius() + v.radius();
        crowded += d2 < sq(width);
        auto &run = overlap[id * records.size() + other];
        run = d2 < sq(width * .8f) ? run + 1 : 0;
        severe += run > 0;
        longestOverlap = std::max(longestOverlap, run);
      }
    }
    peak = std::max(peak, engaged);
    quiet = pressure >= 8 && !damage ? quiet + 1 : 0;
    longest = std::max(longest, quiet);
  }
};

void run(bool mixed) {
  auto s = frontier(2, mixed ? 914 : 913);
  World w(s, layout);
  std::vector<int> army;
  for (int seat = 0; seat < 2; ++seat) {
    float sign = seat ? 1.f : -1.f;
    for (int i = 0; i < strength; ++i) {
      int rank = i / files;
      Point p{sign * (17.f + rank * 1.09f), (i % files - 8) * 1.09f + (mixed ? sign * .21f : 0.f)};
      Kind kind = mixed && rank >= ranks - 2 ? Bowman : Guard;
      auto &u = w.objects[w.spawn(kind, seat, p)];
      while (!jobAllowed(Job::Archer, u.appearance))
        ++u.appearance;
      for (auto &piece : u.outfit.worn)
        piece.fit = battle::people::bodyFor(u.appearance);
      u.angle = u.lastAngle = -sign * battle::pi / 2;
      army.push_back(u.id);
    }
  }
  w.rebuild();
  Community host(w);
  for (int seat = 0; seat < 2; ++seat) {
    Command march{Verb::AttackMove, 0, 0, {seat ? -18.f : 18.f, 0}};
    auto &town = const_cast<TownView &>(host.view(seat));
    for (auto &r : town.adults) {
      r.job = w.objects[r.id].kind == Guard ? Job::Watch : Job::Archer;
      r.nextPay = tickRate * 3;
      march.ids.push_back(r.id);
    }
    check(march.ids.size() == strength, "incomplete regiment");
    issue(host, seat, {Verb::Formation, int(Formation::Line)});
    issue(host, seat, march);
  }
  Clash a;
  a.records.resize(w.objects.size());
  a.overlap.resize(w.objects.size() * w.objects.size());
  for (int i = 0; i < 26 * tickRate; ++i) {
    host.step();
    a.observe(w, army);
  }
  std::printf("%s  engaged %d/%d  first wound tick %d  wounds %d  losses %d/%d  max quiet %d ticks\n"
              "  swings %d  contacts %d  cancelled %d  switches %d  reversals %d\n"
              "  nearest enemy %.3f m  ally %.3f m  crossings %d  crowded %d severe %d longest %d ticks\n",
              mixed ? "Mixed" : "Shields", a.peak, 2 * strength, a.firstHit, a.wounds, a.losses[0],
              a.losses[1], a.longest,
              a.starts, a.contacts, a.cancelled, a.switches, a.reversals, std::sqrt(a.closest),
              std::sqrt(a.closestAlly), a.crossings, a.crowded, a.severe, a.longestOverlap);
  std::printf("  sub-.60 %d pair-ticks  allied crossings %d  turns %d  width +3s %.2f m  "
              "contact slide mean %.2f cm, worst %.2f cm/tick\n",
              a.tight, a.allyCrossings, a.turns, a.right - a.left, 100.f * a.slide / std::max(a.planted, 1),
              100.f * a.worstSlide);
  check(a.advanced[0] && a.advanced[1] && a.peak >= strength, "a regiment failed to advance");
  check(a.losses[0] && a.losses[1] && a.firstHit <= 8 * tickRate && a.longest < 3 * tickRate,
        "combat stalled in a contested line");
  check(!a.crossings && !a.allyCrossings, "a pair passed through each other between ticks");
  check(!a.tight && a.longestOverlap <= 1, "soldiers converged inside another body");
  check(a.contacts > strength && a.reversals * 10 < a.starts && a.cancelled * 10 < a.starts &&
            a.turns * 20 < a.starts,
        "unstable targets or wind-ups");
  // Allow a little settling as another soldier pushes up from behind.
  check(a.slide < .01f * a.planted && a.worstSlide < .10f, "sliding sideways through a strike");
}

} // namespace
int main() try {
  run(false);
  run(true);
} catch (const std::exception &e) {
  std::fprintf(stderr, "%s\n", e.what());
  return 1;
}
