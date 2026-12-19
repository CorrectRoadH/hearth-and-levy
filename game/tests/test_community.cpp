#include "town/view.hpp"
#include <cstdio>
#include <cstdlib>
using namespace battle::rts;
using enum Kind;
void check(bool ok, const char *why) {
  if (!ok) {
    std::fprintf(stderr, "Town test failed: %s\n", why);
    std::exit(1);
  }
}
int main() {
  Settings config;
  config.slots[1].seat = Seat::Human;
  World w(config, Community::found);
  Community town(w);
  auto &t = town.view(0);
  auto &side = w.sides[0];
  check(t.adults.size() == 8 && t.families.size() == 4 && !w.count(0, Guard), "founders");
  check(!town.request(0, {Verb::Train, int(Worker), 0, {}, {side.base}}).empty(), "instant spawn");
  check(!town.request(0, {Verb::Assign, int(Job::Watch), 0, {}, {town.view(1).adults[0].id}}).empty(),
        "ownership");
  check(town.request(0, {Verb::Pledge, int(Job::Ore), 2}).empty(), "ore bonus");
  bool slept = false, staffed = false, shot = false, hit = false;
  World guest(config, [](World &empty) { empty.managed = true; });
  TownView ledger;
  int raider = 0;
  std::vector<int> founders;
  for (auto a : t.adults)
    founders.push_back(a.id);
  for (int i = 0; i < Community::day * 5; i++) {
    if (i == Community::day) {
      // Start a hostile archer within range of the completed hall. Damage must
      // travel through combat, family memory and the volunteers' job choice.
      raider = w.spawn(Bowman, 1, side.capital + battle::Point{9, 0});
      w.sight[1].reveal(w.objects[raider].p, 18.f);
      check(w.apply(1, {Verb::Target, 0, side.base, side.capital, {raider}}).empty(), "start raid");
    }
    town.step();
    if (raider && w.tick <= Community::day + tickRate * 10) {
      auto packet = snapshot(w, t, 0);
      wire::Reader reader(packet.data);
      receiveView(reader, guest, ledger, 0);
      for (auto &m : guest.missiles)
        if (m.from == raider && !m.tower)
          shot = true;
      if (!guest.effects.empty() && !guest.remains.empty() && !guest.valid(raider))
        hit = true;
    }
    if (w.tick % tickRate)
      continue;
    for (auto a : t.adults)
      if (int id = w.objects[a.id].inside) {
        auto k = w.objects[id].kind;
        if (k == House)
          slept = true;
        if (k == Forge || k == Barracks)
          staffed = true;
      }
    if (w.tick % (tickRate * 60) == 0)
      std::printf("t=%d houses=%d pop=%zu births=%d ore=%d guard=%d swords=%d market=%d depot=%d forge=%d "
                  "barracks=%d trade=%d food=%d wood=%d stone=%d coins=%d\n",
                  w.tick / tickRate, w.count(0, House), t.adults.size(), t.births, side.ore,
                  w.count(0, Guard), t.armoury[Resource::Sword], w.count(0, Market), w.count(0, Depot), w.count(0, Forge),
                  w.count(0, Barracks), side.trips, side.stock[0], side.stock[1], side.stock[2],
                  side.stock[3]);
  }
  check(w.count(0, House) > 4 && t.families.size() > 4 && slept, "occupied homes");
  check(t.births > 0 && t.adultsGrown > 0 && t.adults.size() > 8, "family growth");
  check(t.raidTick > Community::day && shot && hit, "raid, arrows, casualties and memory");
  check(w.count(0, Market) && side.trips > 0, "trade");
  check(staffed && w.count(0, Guard) > 0, "volunteer watch");
  for (int id : founders)
    check(w.valid(id), "lost founder identity");
  for (auto &f : t.families)
    check(f.coins >= 0 && f.pantry >= 0, "negative family balance");
  int archer = w.nearest(0, side.capital, Guard);
  auto handIn=[&] {
    auto* r=t.find(archer);
    check(r!=nullptr,"missing archer");
    if(!r->equipped.borrowed)return;
    check(r->visit.action==Allocation::Discharge,"forgot to return the old issue");
    const int start=w.tick;
    while(r&&r->visit.active()&&w.tick-start<Community::day){
      town.step();
      r=t.find(archer);
    }
    check(r&&!r->visit.active()&&!r->equipped.borrowed,"the loan did not reach a yard");
  };
  check(archer && town.request(0, {Verb::Assign, int(Job::Archer), 0, {}, {archer}}).empty(),
        "retrain a guard");
  handIn();
  check(w.objects[archer].kind == Worker, "instant archer");
  for (int i = 0; i < 2 * Community::day && w.objects[archer].kind != Bowman; i++)
    town.step();
  if(w.objects[archer].kind!=Bowman){
    std::printf("Training diagnostic. Range %d, public timber %d / stone %d / sword %d / open %d / market %d / money %d\n",
     w.count(0,Range,false),side.stock[1],side.stock[2],t.armoury[Resource::Sword],t.market.wanted[Resource::Wood],t.market.open,side.stock[3]);
    for(auto& r:t.adults){
      auto& u=w.objects[r.id];
      std::printf("person %d choice %d job %d age %d order %d site %d pos %.1f,%.1f load %d\n",
        r.id,int(r.choice),int(r.job),w.tick-r.since,int(u.order.task),r.workplace,u.p.x,u.p.z,u.load);
    }
    for(int id:w.structures)if(w.objects[id].owner==0&&!w.objects[id].complete())
      std::printf("site %d kind %d built %d\n",id,int(w.objects[id].kind),w.objects[id].built);
  }
  check(w.count(0, Range) && w.objects[archer].kind == Bowman && side.trained == 0,
        "archer identity and training");
  check(town.request(0, {Verb::Release, 0, 0, {}, {archer}}).empty(), "stand down order");
  handIn();
  check(w.objects[archer].kind == Worker, "stand down");
}
