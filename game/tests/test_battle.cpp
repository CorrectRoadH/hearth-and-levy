#include <cstdio>
#include <stdexcept>
#include "battle.hpp"
using namespace battle;
void require(bool b, const char* reason) {
  if (!b) throw std::runtime_error(reason);
}
int main() {
  Battle a(144), b(144);
  for (int i = 0; i < 540; i++) a.advance(1. / 60);
  for (int i = 0; i < 1080; i++) b.advance(1. / 120);
  std::printf("9s: %d/%d alive, %d hits, %d blocks, %d misses\n", a.alive[0], a.alive[1], a.hits, a.blocks,
              a.misses);
  require(a.ticks == b.ticks && a.alive == b.alive && a.hits == b.hits && a.blocks == b.blocks,
          "frame rate changed results");
  require(a.hits > 50 && a.blocks > 0 && a.alive[0] < 144 && a.alive[1] < 144, "no battle");
  Battle order(42);
  order.select(0);
  int wing = order.selected();
  require(wing > 0 && wing < 42, "wing selection");
  order.command(Order::march, {-32, -14});
  for (int i = 0; i < 540; i++) order.tick();
  for (auto& u : order.units)
    if (u.selected) require(u.p.x < -24, "march failed");
  order.select(-1);
  order.command(Order::hold);
  require(order.selected() == order.alive[0], "select survivors");
  Battle duel(1);
  duel.units[0].p = {-.66f, 0};
  duel.units[1].p = {.66f, 0};
  for (auto& u : duel.units) {
    u.phase = .57f;
    u.target = 1 - u.side;
  }
  duel.tick();
  require(duel.blocks == 2 && duel.hits == 0, "mutual clash");
  require(a.severances > 0 && a.wounds.size() > 0, "missing combat wounds");
  for (const auto& unit : a.units) require(!unit.severed || !unit.alive(), "living casualty");
  Battle mass(maxArmy);
  for (int i = 0; i < 150; i++) mass.tick();
  require(mass.hits > 0 && mass.units.size() == maxArmy * 2, "max armies never met");
  for (auto& u : mass.units)
    require(std::isfinite(u.p.sq()) && std::abs(u.p.x) <= 88 && std::abs(u.p.z) <= 88, "escaped arena");
  for (int i = 0; i < 6000 && !a.ended(); i++) a.tick();
  require(a.ended(), "stalemate");
  std::puts("Tactics passed");
}
