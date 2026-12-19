#include "town/ambitions.hpp"
#include "town_fixture.hpp"

using namespace town_test;
namespace {
using Wish = Ambitions::Wish;

// A detached private book allows a test to inspect outcomes without
// exposing the live Community's goals to a guest, HUD or save packet.
struct Village : Game {
  TownView ledger = t;
  Resident &person = ledger.adults.front();
  Family &family = ledger.families[person.family];
  Ambitions book;
  int barracks = spawn(Barracks, {0, -10});
  int range = spawn(Range, {5, -12});
  int field = spawn(Farm, {14, 3});

  Village() {
    person.manualUntil = 0;
    person.post = {};
    person.choice = Job::Auto;
  }
  const Ambitions::Goal &goal() const {
    auto *found = book.find(id);
    check(found != nullptr, "resident has a goal");
    return *found;
  }
  void choose(Wish wish) {
    for (int i = 1; i <= 500; ++i) {
      w.tick = i * tickRate;
      book = {};
      book.refresh(w, ledger, 0, false);
      if (goal().wish == wish)
        return;
    }
    check(false, "goal available for an eligible resident");
  }
  void ticket(Job job, int number, Pact pact = Pact::Wage) {
    person.job = job;
    auto &a = person.agreement;
    a = {};
    a.begin = w.tick;
    a.ticket = number;
    a.pact = pact;
  }
  void settle(int earnedBefore = 0) { book.settled(w, ledger, person, u, earnedBefore); }
};

void motives() {
  Village g;
  g.choose(Wish::Provision);
  const auto selected = g.goal();
  check(selected.job == Job::Food || selected.job == Job::Timber, "household goal selects real supplies");
  auto bid = [&] { return g.book.influence(g.w, g.ledger, g.person, g.u, selected.job, g.field); };
  auto outing = [&] { return g.book.outing(g.w, g.ledger, g.person, g.u); };
  check(bid() > 0 && bid() < 7 && outing() == selected.job,
        "bounded interest influences work and free time");
  g.book.refresh(g.w, g.ledger, 0, false);
  check(selected == g.goal(), "no reroll at each decision");
  auto blocked = [&] { return !bid() && outing() == Job::Auto; };
  g.person.choice = Job::Stone;
  check(blocked(), "respect volunteered or assigned role");
  g.person.choice = Job::Auto;
  g.person.freeUntil = g.w.tick + 5;
  check(blocked(), "respect requested time off");
  g.person.freeUntil = 0;
  g.person.preference = Job::Explore;
  check(blocked(), "respect specific personal task");
  g.person.preference = Job::Auto;
  g.person.manualUntil = g.w.tick + 1;
  check(blocked(), "respect direct command");
  g.person.manualUntil = 0;
  g.u.pose(Stance::Ready, g.w.tick);
  check(blocked(), "no changes under direct control");
  g.u.pose(Stance::Auto, g.w.tick);
  g.ledger.market.office.resident = g.id;
  check(blocked(), "respect appointed trader");
  g.ledger.market.office.resident = 0;
  g.family.hunger = 1;
  check(blocked(), "protect household meals");
  g.family.hunger = 0;
  g.family.pantry = 3;
  g.book.refresh(g.w, g.ledger, 0, false);
  check(blocked(), "protect two household meals before discretionary work");
  g.family.house = g.w.nearest(0, g.u.p, House);
  g.ledger.homes.push_back({g.family.house, g.family.id});
  auto &stored = g.ledger.homes.back().stock[Resource::Food];
  ++stored;
  g.book.refresh(g.w, g.ledger, 0, false);
  check(bid() > 0 && outing() == selected.job, "count food already at home");
  g.family.children.emplace_back();
  g.book.refresh(g.w, g.ledger, 0, false);
  check(blocked(), "protect children's meals too");
  g.family.children.pop_back();
  --stored;
  g.family.pantry = 5;
  int reserve = g.side.stock[0];
  g.side.stock[0] = int(g.ledger.adults.size()) * 2 - 1;
  g.book.refresh(g.w, g.ledger, 0, false);
  check(blocked(), "respect low town stock even when this household has food");
  g.side.stock[0] = reserve;
  g.ledger.bonus[int(Job::Stone)] = 1;
  g.book.refresh(g.w, g.ledger, 0, false);
  check(blocked(), "protect paid town goals");
  g.ledger.bonus.fill(0);
  g.ledger.watch.contact = g.w.tick;
  g.book.refresh(g.w, g.ledger, 0, false);
  check(blocked(), "stand down during raid");
  g.ledger.watch.contact = -1;
  g.book.refresh(g.w, g.ledger, 0, true);
  check(blocked(), "protect the town centre, food and defences");
  g.book.refresh(g.w, g.ledger, 0, false);
  check(bid() > 0 && selected == g.goal(), "resume original plans in peacetime");
}

void outcomes() {
  Village g;
  g.choose(Wish::Provision);
  const auto chosen = g.goal();
  auto good = chosen.job == Job::Food ? Resource::Food : Resource::Wood;
  g.ticket(chosen.job, 1, Pact::Personal);
  auto &a = g.person.agreement;
  a.good = good;
  a.progress = 7;
  g.settle();
  check(!g.goal().progress, "uncarried promise cannot count as a delivery");
  a.ticket = 2;
  a.stage = Delivery::Returning;
  a.pact = Pact::Wage;
  g.settle();
  check(!g.goal().progress, "town delivery cannot fill a private order");
  a.ticket = 3;
  a.pact = Pact::Personal;
  a.progress = 2;
  g.person.possessions[good] = 2;
  g.settle();
  g.settle();
  check(g.goal().progress == 2, "personal delivery counted only once");
  a.ticket = 4;
  a.progress = chosen.target - 2;
  g.person.possessions[good] += a.progress;
  const auto before = g.person;
  auto purse = g.family.coins;
  g.settle();
  check(g.goal().done() && g.person == before && g.family.coins == purse,
        "goal pays no free coins, goods or skills");
  g.w.tick += Community::day / 8;
  g.book.refresh(g.w, g.ledger, 0, false);
  check(!g.goal().done() && g.goal().began == g.w.tick, "finished goal makes way for a new one");

  g.choose(Wish::Savings);
  g.ticket(Job::Timber, 5);
  g.family.coins += 50;
  g.settle();
  check(!g.goal().progress, "inheritance or grants are not earnings");
  g.family.coins = 0;
  ++a.ticket;
  g.person.earned = g.goal().target;
  g.settle();
  check(!g.goal().done(), "earnings must survive household spending");
  ++a.ticket;
  g.ledger.pay(g.person, 8);
  g.settle(g.person.earned - 8);
  check(g.goal().done(), "income and a protected purse reach the saving goal");

  g.choose(Wish::Study);
  const auto study = g.goal();
  g.ticket(study.job, 8);
  g.settle();
  check(!g.goal().progress, "job title alone cannot teach a skill");
  auto skill = skillFor(study.job);
  g.person.skills.learn(skill, 25, g.w.config.skills);
  ++a.ticket;
  g.settle();
  check(g.goal().progress == 25 && !g.goal().done(), "credited practice only");
  g.person.skills.learn(skill, 75, g.w.config.skills);
  ++a.ticket;
  g.settle();
  check(g.goal().done() && g.person.skills.rank[int(skill)] == 1, "new life skill is a real milestone");
}

void roles() {
  Village g;
  g.choose(Wish::Watch);
  auto job = g.goal().job;
  check(jobAllowed(job, g.w.personSeed(g.id)), "training eligibility");
  g.ticket(job, 1);
  auto &a = g.person.agreement;
  a.issue.pieces.weapon = Resource::Sword;
  g.settle();
  check(!g.goal().done(), "reserving kit is not a promotion");
  ++a.ticket;
  g.u.kind = job == Job::Watch ? Guard : Bowman;
  g.settle();
  check(g.goal().done(), "kit and completed role change");
  g.w.tick += Community::day / 8;
  g.book.refresh(g.w, g.ledger, 0, false);
  check(g.goal().wish == Wish::Savings && !g.goal().progress, "new soldier plans for household income");
  g.family.coins += 50;
  g.book.refresh(g.w, g.ledger, 0, false);
  check(!g.goal().progress, "gift does not count as watch pay");
  g.ledger.pay(g.person, g.goal().target);
  g.book.refresh(g.w, g.ledger, 0, false);
  check(g.goal().done(), "actual watch pay can fulfil a saving goal");
  g.u.kind = Worker;
  g.choose(Wish::Explore);
  g.ticket(Job::Explore, 3, Pact::Personal);
  g.u.order.task = Task::Move;
  g.settle();
  check(!g.goal().done(), "turning back does not count as arrival");
  ++a.ticket;
  g.u.order.task = Task::Idle;
  g.settle();
  check(g.goal().done(), "return from scouting");
  g.choose(Wish::Home);
  g.ticket(Job::Build, 5);
  g.person.workplace = g.field;
  a.progress = g.goal().target;
  g.settle();
  check(!g.goal().progress, "fields do not complete a housing goal");
  ++a.ticket;
  g.person.workplace = g.w.nearest(0, g.u.p, House);
  g.settle();
  check(g.goal().done(), "real work on a dwelling");
  bool restricted = false;
  for (int n = 1; n <= 70; ++n) {
    g.w.tick = n * tickRate;
    g.book = {};
    g.book.refresh(g.w, g.ledger, 0, false);
    for (const auto &r : g.ledger.adults) {
      auto *goal = g.book.find(r.id);
      if (!jobAllowed(Job::Watch, g.w.personSeed(r.id)))
        restricted = true;
      check(goal && jobAllowed(goal->job, g.w.personSeed(r.id)), "no disallowed profession selected");
    }
  }
  check(restricted, "tested a resident ineligible for an armoured role");
}

void privacy() {
  Game g;
  g.step(tickRate);
  auto owner = snapshot(g.w, g.t, 0);
  auto rival = snapshot(g.w, g.host.view(1), 1);
  Ambitions privateBook;
  privateBook.refresh(g.w, g.t, 0, false);
  check(privateBook.find(g.id) && owner.data == snapshot(g.w, g.t, 0).data &&
            rival.data == snapshot(g.w, g.host.view(1), 1).data,
        "hidden intentions have no wire representation");
  check(ambitionClue(g.host.view(1), g.r()).empty(), "foreign subjects have no clue");
  g.personal(Job::Timber);
  g.until([&] { return g.r().possessions[Resource::Wood] > 0; }, 45);
  auto facts = snapshot(g.w, g.t, 0);
  World guest(config(), [](World &w) { w.managed = true; });
  wire::Reader input(facts.data);
  TownView view;
  receiveView(input, guest, view, 0);
  auto *visible = view.find(g.id);
  auto clue = ambitionClue(g.t, g.r());
  check(visible && !clue.empty() && clue == ambitionClue(view, *visible),
        "owner sees the same earned clue over LAN");
  check(ambitionClue(g.host.view(1), g.r()).empty(), "no clue about a rival after an achievement");
}

void opening() {
  Settings settings;
  settings.seed = 2187;
  World w(settings, Community::found);
  Community town(w);
  int before = coins(w, town);
  for (int i = 0; i < 120 * tickRate; ++i)
    town.step();
  auto &t = town.view(0);
  check(!w.finished() && w.valid(w.sides[0].base) && w.objects[w.sides[0].base].complete(),
        "town centre completed in opening");
  check(coins(w, town) == before, "no free fortunes from personal goals");
  check(std::ranges::any_of(t.adults, [&](const auto &r) { return !ambitionClue(t, r).empty(); }),
        "visible evidence from opening work");
}
} // namespace

int main() {
  motives();
  outcomes();
  roles();
  privacy();
  opening();
  std::puts("Resident goals, voluntary work, economic settlement and owner-only clues passed");
}
