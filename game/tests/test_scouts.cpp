#include "town_fixture.hpp"

using namespace town_test;
namespace {
enum class Test { Survey, Recall, Threat };
void townWalk(Test mode) {
  Settings cfg;
  cfg.seed = 2187;
  cfg.map = Map::Frontier;
  World w(cfg, Community::found);
  for (int player : {0, 1})
    w.sides[player].stock = {2000, 500, 200, 1000};
  Community host(w);
  World replica(cfg, [](World &w) { w.managed = true; });
  TownView ledger;
  auto refresh = [&] {
    auto bytes = snapshot(w, host.view(0), 0);
    wire::Reader r(bytes.data);
    receiveView(r, replica, ledger, 0);
    check(ledger.survey == host.view(0).survey, "scout ledger changed in transit");
  };
  int scout = 0, patrol = 0;
  Point sighting{};
  bool fled = false;
  for (int step = 0; step < 4 * Community::day; ++step) {
    host.step();
    const auto &t = host.view(0);
    const auto &report = t.survey;
    if (!scout)
      for (const auto &r : t.adults)
        if (r.job == Job::Explore && r.agreement.due - r.agreement.begin > 90 * tickRate)
          scout = r.id;
    if (!scout)
      continue;
    auto &u = w.objects[scout];
    if (!patrol && distance(w.sides[0].capital, u.p) > 35.f) {
      refresh();
      check(!ledger.survey.returned && !ledger.survey.observed, "remote report before return");
      if (mode == Test::Recall) {
        check(host.request(0, {Verb::Hold, 0, 0, {}, {scout}}).empty(), "recall rejected");
        for (int i = 0; i < tickRate * 3; ++i)
          host.step();
        check(!u.recon && u.order.task == Task::Guard && t.find(scout)->manualUntil > w.tick &&
                  !t.survey.returned, "autonomy took a recalled scout back");
        return;
      }
      if (mode == Test::Threat) {
        sighting = u.p + (u.p - w.sides[0].capital).unit() * 8.f;
        patrol = w.spawn(Guard, 1, sighting);
        w.objects[patrol].order.task = Task::Guard;
        w.rebuild();
      } else
        patrol = -1;
    }
    if (patrol > 0 && u.urgent && !fled) {
      check(w.visible(0, w.objects[patrol]), "scout fled an unseen patrol");
      sighting = w.objects[patrol].p;
      fled = true;
    }
    if (!report.returned)
      continue;
    refresh();
    check(scout == report.resident && !u.recon, "wrong or still active scout");
    check(report.observed && report.observed < report.returned &&
          distance(w.sides[0].capital, report.point) > 30.f, "report without distant sight");
    check(distance(w.sides[0].capital, w.objects[report.resident].p) <= 12.f,
          "scout reported before coming home");
    if (mode == Test::Threat)
      check(fled && report.turnedBack && report.owner == 1 && report.hostiles == 1 &&
                distance(report.point, sighting) < 1.f, "scout lost the dated patrol sighting");
    return;
  }
  check(false, "town never surveyed a road");
}
} // namespace

int main() {
  townWalk(Test::Survey);
  townWalk(Test::Recall);
  townWalk(Test::Threat);
  std::puts("Scouting passed. Physical survey, private report, recall and flight from a visible patrol.");
}
