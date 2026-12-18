#pragma once
#include "rts/world.hpp"

namespace battle::rts {
// Only an authoritative Session owns a Community. TownView is a player's
// private ledger, copied to their guest alongside the visible part of the map.
enum class Job : uint8_t { Auto, Build, Food, Timber, Stone, Ore, Smith, Watch, Trade, Archer, Count };
struct Family {
  int house = 0, coins = 18, pantry = 5, memory = 0, hunger = 0, births = 0;
  std::vector<int> children; // birthdays, relative to the common game clock
};
struct Resident {
  int id = 0, family = 0;
  Job job = Job::Auto, choice = Job::Auto;
  int workplace = 0, since = 0, manualUntil = 0;
};
struct TownView {
  std::vector<Family> families;
  std::vector<Resident> adults;
  std::array<int, int(Job::Count)> bonus{};
  int armour = 0, foodPrice = 1, births = 0, adultsGrown = 0, raidTick = -1;
};
class Community {
public:
  static constexpr int day = 120 * tickRate;
  static int hour(int tick) { return (6 + 24 * (tick % day) / day) % 24; }
  static void found(World &);
  explicit Community(World &);
  std::string request(int player, const Command &);
  void step();
  const TownView &view(int player) const { return towns[player]; }

private:
  World &w;
  std::array<TownView, players> towns;
  void schedule(int, TownView &);
  void growFamilies(TownView &);
  void needs(int, TownView &);
  void leave(Object &);
  int project(int player, Kind k, Point point);
};
} // namespace battle::rts
