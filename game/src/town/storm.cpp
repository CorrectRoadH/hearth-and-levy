#include "community.hpp"
#include "siege.hpp"

namespace battle::rts {
using enum Kind;

// Later in a match a computer council goes for a rival's town itself. A town
// centre stays where it was last seen, so an old sighting will do. The people
// sheltering inside shoot, which takes either a crowd of soldiers or a ram.
const Community::Report *Community::assault(int player, const TownView &t) const {
  const auto plan = ambition(w.config.slots[player].seat);
  if (!plan.storms || w.tick < plan.storms * day || !covets(player, t))
    return nullptr;
  const auto &intel = reports[player];
  const Point home = w.sides[player].capital;
  const Report *hall = nullptr;
  for (const auto &s : intel.stores)
    if (s.kind == Town && w.sides[s.owner].defeated < 0 && intel.truceUntil[s.owner] <= w.tick &&
        (!hall || distance(s.p, home) < distance(hall->p, home)))
      hall = &s;
  return hall;
}

// From a few days before its first storm a council arms for a siege.
bool Community::besieging(int player) const {
  const auto &seat = w.config.slots[player];
  const auto plan = ambition(seat.seat);
  return seat.bot() && w.config.map != Map::Frontier && plan.storms &&
         w.tick >= (plan.storms - Ambition::drills) * day;
}

// Enough soldiers stand ready, so money and timber are put by for the ram.
bool Community::savesForRam(int player, const TownView &t) const {
  return besieging(player) && machines[player].empty() && !t.war.active() &&
         t.war.ready - t.war.reserve >= ambition(w.config.slots[player].seat).escort - Ambition::ramCrew;
}

void Community::saveUp(int player, TownView &t) {
  auto &intel = reports[player];
  auto &goal = t.market.goal;
  const bool saving = savesForRam(player, t);
  if (saving == intel.saving)
    return;
  intel.saving = saving;
  if (saving) {
    intel.usualGold = goal[Resource::Gold];
    intel.usualWood = goal[Resource::Wood];
    goal[Resource::Gold] = std::max(goal[Resource::Gold], spec(Ram).cost[3] + 10);
    goal[Resource::Wood] = std::max(goal[Resource::Wood], spec(Ram).cost[1] + 20);
  } else {
    goal[Resource::Gold] = intel.usualGold;
    goal[Resource::Wood] = intel.usualWood;
  }
}

int Community::ramOf(int player) const {
  return machines[player].empty() ? 0 : machines[player].front();
}

// The ram costs what it costs any town, and its three hands leave the watch.
bool Community::orderRam(int player, std::vector<int> &available) {
  if (int(available.size()) < Ambition::ramCrew || !w.count(player, Armoury) || !w.sides[player].canPay(spec(Ram).cost))
    return false;
  if (!fitRam(player, {Verb::Train, int(Ram), 0, {}, available}).empty())
    return false;
  reports[player].ramSince = w.tick;
  std::erase_if(available, [&](int id) { return siegePost(w, *towns[player].find(id)) != 0; });
  return true;
}

// Its crew walks home once the fighting is over. Nobody hauls the ram back.
void Community::retireRam(int player) {
  while (!machines[player].empty())
    releaseCrew(player, machines[player].back());
}

// Soldiers keep pace with the ram so that they reach the town together.
bool Community::escortRam(int player, const std::vector<int> &party) {
  const int id = ramOf(player);
  if (!w.valid(id) || w.objects[id].kind != Ram)
    return false;
  auto &ram = w.objects[id];
  const Point goal = towns[player].war.objective;
  if (ram.order.task != Task::AttackMove && ram.order.task != Task::Attack) {
    w.issue(ram, {Task::AttackMove, 0, goal, true});
    ram.order.raid = true;
  }
  if (distance(ram.p, goal) < 26.f)
    return false;
  const Point ahead = (goal - ram.p).unit();
  int place = 0;
  for (int member : party) {
    auto &u = w.objects[member];
    const int file = place++;
    const Point spot = ram.p + ahead * (5.f + 1.4f * float(file / 4)) + right(ahead) * (1.6f * (float(file % 4) - 1.5f));
    if (u.enemy || u.swing >= 0 || distance(u.order.p, spot) < 4.f)
      continue;
    w.issue(u, {Task::AttackMove, 0, w.nav.clear(spot) ? spot : ram.p, true});
    u.order.raid = true;
  }
  return true;
}

// Nobody turns back while the hall is about to give way.
bool Community::breaking(int player) const {
  const auto &c = towns[player].war;
  if (!reports[player].storming || c.stage != WarStage::March || w.sight[player].at(c.objective) != 2)
    return false;
  const auto *hall = observedStore(c);
  return hall && 5 * hall->hp < 4 * hall->maxHp;
}

// A party sent for the town itself leaves houses and bystanders alone and
// pulls down the hall. Whoever is attacked on the way there fights back first.
void Community::stormHall(int player, const std::vector<int> &party) {
  auto &c = towns[player].war;
  for (int id : party) {
    auto &u = w.objects[id];
    if (!u.enemy && u.swing < 0 && distance(u.order.p, c.objective) > 1.f) {
      w.issue(u, {Task::AttackMove, 0, c.objective, true});
      u.order.raid = true;
    }
  }
  if (w.sight[player].at(c.objective) != 2)
    return;
  const Object *hall = observedStore(c);
  if (!hall) {
    recall(player, WarOutcome::Empty);
    return;
  }
  // Once through the gate nobody stops for the towers beside it.
  auto strike = [&](Object &u, Passage via) {
    if (distance(u.p, hall->p) > 21.f || w.nav.separated(u.p, hall->p, via))
      return;
    bool pressed = false;
    if (u.kind != Ram)
      w.space.around(u.p, 6.f, [&](int other) {
        const auto &foe = w.objects[other];
        pressed |= mobile(foe.kind) && foe.active() && foe.armedThreat() && w.enemy(player, foe.owner) &&
                   w.visible(player, foe);
      });
    const Task task = pressed ? Task::AttackMove : Task::Attack;
    if (u.order.task != task || u.order.target != hall->id)
      w.issue(u, {task, hall->id, hall->p, true});
  };
  for (int id : party)
    strike(w.objects[id], Passage::Foot);
  if (const int id = ramOf(player); w.valid(id) && w.objects[id].kind == Ram)
    strike(w.objects[id], Passage::Siege);
}
} // namespace battle::rts
