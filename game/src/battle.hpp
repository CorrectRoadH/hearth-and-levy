#pragma once
#include "people/motion.hpp"
namespace battle {
constexpr int maxArmy = 12288;
enum class Order { charge, hold, march, assault };
struct Soldier : Motion {
  Point goal;
  int target=-1;
  Order order=Order::charge;
  float wait=0;
};
struct Impact {
  Point p;
  float age;
  bool blocked;
  uint32_t seed;
};

struct Wound {
  Point p, direction;
  int tick;
  uint32_t seed;
  float height;
  bool fatal;
};

class Battle {
 public:
  explicit Battle(int each, uint32_t seed = 913);
  void tick();
  void select(int wing);  // -1 for the entire army
  void command(Order order, Point goal = {});
  void advance(double dt);
  int selected() const;
  int each;
  int ticks = 0, hits = 0, blocks = 0, misses = 0;
  float alpha = 0, extentX, extentZ;
  std::vector<Soldier> units;
  std::array<int, 2> alive{};
  std::vector<Impact> impacts;
  std::vector<Wound> wounds;
  int severances = 0;
  bool ended() const { return !alive[0] || !alive[1]; }
  float time() const { return (float(ticks) + alpha) * step; }

 private:
  struct Action {
    Point velocity;
    int enemy = -1, damage = 0;
    bool block = false;
    int cut = 0;
    Point impulse{};
    float phase = 1;
  };
  std::vector<Action> actions;
  std::vector<int> grid, next;
  std::array<std::array<int, 96>, 2> front{};
  uint32_t seed_;
  double remainder = 0;
  void locate();
  void plan(int i);
  void fight(int i);
};
}  // namespace battle
