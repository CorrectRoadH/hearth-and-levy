#include "town_fixture.hpp"

using namespace town_test;

namespace {
void view(const World &w, const Community &host, int id, bool visible) {
  World copy(w.config, [](World &x) { x.managed = true; });
  TownView ledger;
  auto bytes = snapshot(w, host.view(0), 0);
  wire::Reader reader(bytes.data);
  receiveView(reader, copy, ledger, 0);
  check(copy.valid(id) == visible && !ledger.find(id), "foreign band or hidden data in civic rolls");
  if (visible) {
    const auto &u = copy.objects[id];
    check(u.owner == w.objects[id].owner && u.kind == w.objects[id].kind &&
              u.appearance == w.objects[id].appearance && u.arms == w.objects[id].arms && !u.load,
          "public bandit appearance, ownership or private bag");
  }
}

void expel(Community &host, World &w, int slot, int id) {
  auto &t = const_cast<TownView &>(host.view(slot));
  auto *r = t.find(id);
  check(r && r->id != t.leader.resident, "missing resident");
  auto appearance = w.objects[id].appearance;
  auto start = w.objects[id].p;
  auto population = w.sides[slot].population;
  auto count = w.actors.size();
  r->offences = 2;
  r->debt = 4;
  auto result = host.request(slot, {Verb::Justice, int(Justice::Exile), 0, {}, {id}});
  check(result.empty(), result.c_str());
  const auto &u = w.objects[id];
  check(w.actors.size() == count && !t.find(id) && u.active() && u.appearance == appearance &&
            u.p == start && u.kind == Worker && bandit(u.owner), "exile replaced or moved the resident");
  check(w.sides[slot].population == population - 1 && w.sides[u.owner].population > 0,
        "exile counted twice");
  check(!host.request(slot, {Verb::Hold, 0, 0, {}, {id}}).empty(), "former town controlled an exile");
  check(!host.request(u.owner, {Verb::Hold, 0, 0, {}, {id}}).empty(), "band claimed a lobby seat");
}

void camps() {
  auto cfg = config();
  cfg.seed = 2187;
  World w(cfg, Community::found);
  Community host(w);
  const auto &town = host.view(0);
  auto soldier = std::ranges::find_if(town.adults, [&](const Resident &r) {
    return r.id != town.leader.resident && jobAllowed(Job::Watch, w.personSeed(r.id));
  });
  check(soldier != town.adults.end(), "no potential watch volunteer");
  const int first = soldier->id;
  const int second = town.adults[first == town.adults[3].id ? 1 : 3].id;
  const int third = host.view(1).adults[1].id;
  for (int slot : {0, 1}) {
    auto p = w.sides[slot].capital + Point{slot ? -53.f : 53.f, 6.f};
    w.spawn(Tree, -1, p);
    check(!host.request(slot, {Verb::Plan, int(Camp), 0, w.sides[slot].capital + Point{0, -12}}).empty(),
          "civic building menu admitted a bandit camp");
  }
  check(!host.request(0, {Verb::Justice, int(Justice::Exile), 0, {}, {first}}).empty(),
        "exile without an open case");
  auto &person = *const_cast<TownView &>(host.view(0)).find(first);
  ++person.possessions[Resource::Sword];
  ++person.possessions[Resource::Shield];
  person.pocket = 7;
  expel(host, w, 0, first);
  view(w, host, first, true);
  expel(host, w, 0, second);
  expel(host, w, 1, third);
  const int a = w.objects[first].owner, b = w.objects[third].owner;
  check(w.allied(a, w.objects[second].owner) && w.enemy(a, b) && w.enemy(a, 0) && w.enemy(b, 1),
        "band allegiances");
  check(w.safeConduct(0, w.objects[first]), "no safe exit from town");
  const auto &band = host.banditFactions().groups[a - players];
  const auto &rival = host.banditFactions().groups[b - players];
  const auto &exile = band.people.front().person;
  check(exile.id == first && exile.pocket == 7 && !exile.possessions[Resource::Sword] &&
            !exile.possessions[Resource::Shield] && exile.equipped.ownsWeapon() && w.objects[first].shield() &&
            w.objects[second].arms.empty(), "lost possessions or free arms on exile");
  check(band.people.size() == 2 && rival.people.size() == 1 && !band.camp && !rival.camp,
        "camp appeared before anyone reached the woods");
  bool cut = false, built = false, raided = false, sighted = false, hidden = false;
  for (int n = 0; n < 3 * Community::day && !w.finished(); ++n) {
    host.step();
    for (int id : {first, second, third}) {
      auto &u = w.objects[id];
      cut |= u.order.task == Task::Gather && u.cargo == Resource::Wood && u.load;
      built |= u.order.task == Task::Build && u.order.target && w.objects[u.order.target].kind == Camp;
    }
    if (!hidden && !w.visible(0, w.objects[first])) {
      hidden = true;
      view(w, host, first, false);
    }
    if (band.camp && rival.camp && w.objects[band.camp].complete() && w.objects[rival.camp].complete()) {
      const auto &camp = w.objects[band.camp];
      check(camp.owner == a && camp.kind == Camp && distance(w.sides[0].capital, camp.p) > 30.f,
            "invalid hideout");
      raided |= band.returnBy > w.tick;
      sighted |= raided && host.view(0).watch.hostiles > 0;
      if (sighted)
        break;
    }
  }
  check(cut && built && band.camp && rival.camp, "camp lacked timber, builders or a second team");
  check(hidden && raided && sighted, "no physical dispatch and watch response");
}

// Put a new exile at the edge of the existing gang's sight. The camp can
// take them in only after a physical meeting.
void recruitment() {
  auto cfg = config();
  cfg.seed = 2187;
  World w(cfg, Community::found);
  Community host(w);
  int founder = host.view(0).adults[1].id;
  ++const_cast<TownView &>(host.view(0)).find(founder)->possessions[Resource::Sword];
  w.spawn(Tree, -1, w.sides[0].capital + Point{53, 6});
  expel(host, w, 0, founder);
  const auto &camp = host.banditFactions().groups[0];
  for (int n = 0; n < Community::day && (!camp.camp || !w.objects[camp.camp].complete()); ++n)
    host.step();
  check(camp.camp && w.objects[camp.camp].complete(), "no host camp for recruitment");
  const auto &t = host.view(1);
  auto candidate = std::ranges::find_if(t.adults, [&](const Resident &r) {
    const auto &u = w.objects[r.id];
    return u.active() && !u.load && r.id != t.leader.resident;
  });
  check(candidate != t.adults.end(), "no available exile");
  const int visitor = candidate->id;
  auto &guest = w.objects[visitor];
  expel(host, w, 1, visitor);
  check(w.enemy(guest.owner, w.objects[founder].owner), "unseen camp recruited from other town");
  guest.p = guest.prev = guest.anchor = camp.site + Point{0, 6.f};
  w.rebuild();
  for (int n = 0; n < tickRate && camp.people.size() == 1; ++n)
    host.step();
  check(camp.people.size() == 2 && camp.people.back().origin == 1 && guest.owner == players &&
            host.banditFactions().groups[1].people.empty() && w.sides[players].population == 2 &&
            !w.sides[players + 1].population, "straggler duplicated, lost or unrelated to camp");
  auto &ram = w.objects[w.spawn(Ram, 1, camp.site + Point{4.f, 0})];
  ram.order = {Task::Attack, camp.camp, camp.site};
  w.objects[camp.camp].hp = 4;
  for (int n = 0; n < 6 * tickRate && camp.camp; ++n)
    host.step();
  check(!camp.camp && !camp.nextRaid && camp.nextSearch > w.tick,
        "cleared camp raided or rebuilt immediately");
}
} // namespace

int main() {
  camps();
  recruitment();
  std::puts("Bandits passed. Exile, independent camps, physical construction, fog and town response.");
}
