#include "army.hpp"
#include <cstdio>
#include <cstdlib>
#include <array>

using namespace battle;
using Vec = std::array<float, 3>;

void require(bool condition, const char* text) {
  if(!condition){
    std::fprintf(stderr,"Pose test failed: %s\n",text);
    std::exit(1);
  }
}

// Reconstruct the tip from the same matrix the vertex shader receives.
Vec tip(const iso_crowd& crowd) {
  const float* m = crowd.instances[0].joints[14];
  return {m[3] + .94f * m[1], m[7] + .94f * m[5], m[11] + .94f * m[9]};
}

float distance(Vec a, Vec b) {
  float sum = 0;
  for (size_t i = 0; i < 3; i++) sum += (a[i] - b[i]) * (a[i] - b[i]);
  return std::sqrt(sum);
}

int main() {
  Army army;
  const iso_camera view{{0, 0, 0}, 0, 6};
  for (int move = 0; move < 4; move++) {
    Battle sim(1);
    auto& attacker = sim.units[0];
    auto& victim = sim.units[1];
    attacker.p = attacker.previous = {-.67f, 0};
    victim.p = victim.previous = {.67f, 0};
    attacker.phase = 0;
    attacker.strike = Strike(move);
    attacker.target = 1;
    victim.order = Order::march;
    victim.goal = victim.p;
    victim.wait = 2;
    int first = -1;
    float largest = 0;
    Vec last = tip(army.pose(sim, view, 1280, 720));
    for (int i = 0; i < 210; i++) {
      sim.advance(1. / 240);
      const auto frame = army.pose(sim, view, 1280, 720);
      require(frame.count == 2, "lost visible unit");
      for (uint32_t j = 0; j < frame.count; j++)
        for (const auto& row : frame.instances[j].joints)
          for (const auto value : row) require(std::isfinite(value), "non-finite pose");
      Vec current = tip(frame);
      if(distance(last,current)>.16f)std::printf("frame %d phase %.3f p %.2f face %.2f now %.3f %.3f %.3f was %.3f %.3f %.3f\n",i,attacker.phase,attacker.p.x,attacker.facing,current[0],current[1],current[2],last[0],last[1],last[2]);
      largest = std::max(largest, distance(last, current));
      last = current;
      if (first < 0 && sim.hits + sim.blocks > 0) first = sim.ticks;
    }
    std::printf("Strike %d: contact tick %d, max tip travel per 1/240 s %.3f m\n", move, first, largest);
    require(largest > .014f && largest < .26f, "blade discontinuity or frozen pose");
    require(first == int(std::ceil(contact * durations[move] * (.93f + .14f * attacker.seed) / step)),
            "incorrect contact tick");
  }
  // Forced terminal cuts provide deterministic coverage of the airborne limb,
  // its ground contact, both wound caps and the persistent decals.
  army.samples = 4;
  for (int joint : {4, 7, 10, 12}) {
    Battle pair(1);
    auto& victim = pair.units[0];
    victim.p = victim.previous = {0, 0};
    victim.severed = joint;
    victim.hp = 0;
    pair.wounds.push_back({victim.p, {1, 0}, 0, 138, 1.15f, true});
    Vec origin{};
    for (int i = 0; i <= 125; i++) {
      victim.death = i * step;
      pair.ticks = i;
      auto frame = army.pose(pair, view, 1280, 720);
      const auto& pose = frame.instances[0];
      const auto& b = pose.joints[joint];
      Vec point{b[3], b[7], b[11]};
      if (i == 0) origin = point;
      if (i == 18) require(distance(origin, point) > .22f && point[1] > .25f, "no detached flight");
      if (i == 125) require(std::abs(point[1]) < .68f && frame.piece_count > 0, "missing landing or blood");
      for (const auto& row : pose.joints)
        for (float x : row) require(std::isfinite(x), "bad injury pose");
    }
  }
  Battle max(maxArmy);
  for (float zoom : {118.f, 25.f, 5.f}) {
    const auto frame = army.pose(max, {{0, 0, 0}, 0, zoom}, 2560, 1440);
    require(zoom == 118.f ? frame.count == 2 * maxArmy : frame.count > 0, "bad crowd visibility");
    require(frame.index_count % 3 == 0, "broken triangles");
    for (uint32_t i = 0; i < frame.index_count; i++) require(frame.indices[i] < frame.vertex_count, "bad index");
  }
}
