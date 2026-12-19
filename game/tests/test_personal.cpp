#include "council_fixture.hpp"
#include "town/personal.hpp"

using namespace council_test;
namespace {
struct Daily : CouncilGame {
  TownView& book = const_cast<TownView&>(t);
  Resident& adult = *book.find(id);
  Family& house = book.families[adult.family];
  int market = spawn(Market, {4, -10});
  int workshop = spawn(Weaver, {6, -5});
  int farm = spawn(Farm, {-2, -7});
  int grove = w.spawn(Tree, -1, side.capital + Point{-7, -4});

  Daily() {
    keepBystanders = true;
    for (auto& f : book.families) {
      f.pantry = 21;
      f.firewood = 5;
    }
    step(16 * tickRate);
    check(house.house && t.market.open, "established household");
  }
  void release() {
    send({Verb::Release, 0, 0, {}, {id}});
    step(tickRate);
  }
  void attend() {
    release();
    check(isLesson(r()) && !r().agreement.progress && !u.inside && r().agreement.price == 1,
          "private lesson requires a walk");
    until([&] { return u.inside && r().agreement.progress > 0; });
    check(isLesson(r()) && u.inside == r().workplace && !t.heldCoins && !t.heldMeals,
          "physical attendance without a wage");
  }
};

uint64_t dayAtWork() {
  Daily g;
  int cash = g.house.coins;
  int treasury = g.side.stock[3];
  g.attend();
  const auto lesson = g.r().agreement.ticket;
  const auto skill = int(skillFor(g.r().job));
  check(g.house.coins == cash && !g.r().skills.practice[skill], "travel alone earned a lesson");
  g.mirror();
  g.until([&] { return g.logged(Entry::Studied); });
  check(g.r().skills.practice[skill] == 25 && g.r().skills.valid(g.w.config.skills) &&
            g.house.coins == cash - 1 && g.side.stock[3] == treasury + 1 &&
            !g.t.mealsCooked && !g.t.textiles.made && !g.r().earned && !g.side.trips,
        "one funded lesson, no goods or wages");
  g.until([&] { return g.r().agreement.publicWork(); });
  int shift = g.r().agreement.ticket;
  check(shift > lesson, "returned to a public shift");
  g.until([&] { return g.r().agreement.personal() && g.r().agreement.ticket > shift; }, 35);
  check(g.t.sowings && g.r().job == Job::Timber && g.r().workplace == g.grove,
        "finished a real public job between two different personal breaks");
  g.until([&] { return g.r().outings >= 2; }, 32);
  check(g.w.tick < Community::day && g.r().outings == 2 && g.logged(Entry::Gathered),
        "two completed voluntary activities within one day");
  g.mirror();
  auto msg = snapshot(g.w, g.host.view(1), 1);
  World other(g.w.config, [](World& w) { w.managed = true; });
  TownView secret;
  wire::Reader packet(msg.data);
  receiveView(packet, other, secret, 1);
  check(!secret.find(g.id) && std::ranges::none_of(secret.history, [&](const Statement& e) {
          return e.resident == g.id;
        }), "another town learned the resident's schedule");
  return g.host.scoutDigest(g.w.digest());
}

void cancelledLesson(bool forced) {
  Daily g;
  g.attend();
  auto previous = g.r().skills;
  int cash = g.house.coins;
  int student = g.u.inside;
  if (forced) {
    g.send(transmitted({Verb::FieldOrder, int(FieldOrder::Move), 0, g.side.capital + Point{6, -4}, {g.id}}));
    check(!g.u.inside && g.u.order.task == Task::Move && !g.r().agreement.active(),
          "field order superseded class immediately");
  } else {
    Command protect{Verb::Household, int(HouseRule::Savings), cash, {}, {g.house.house}};
    protect.serial = g.house.id;
    g.send(protect);
    g.until([&] { return !isLesson(g.r()); });
  }
  const auto& occupants = g.w.objects[student].sheltered;
  check(!g.logged(Entry::Studied) && g.house.coins == cash && g.r().skills == previous &&
            std::ranges::find(occupants, g.id) == occupants.end(),
        "interrupted or unaffordable lesson paid neither fees nor experience");
  g.mirror();
}

void provisions(Resource good, bool carrying) {
  Daily g;
  g.house.policy.trade = Shopping::Closed;
  if (good == Resource::Food) g.house.pantry = 1;
  else g.house.firewood = 0;
  if (carrying) g.adult.possessions[good] = 1;
  int cash = g.house.coins;
  int stock = g.t.balance(g.side, good);
  g.release();
  if (carrying) {
    check(g.r().visit.action == Allocation::Deposit && g.r().visit.automatic && g.u.load == 1,
          "use available personal supplies first");
    g.until([&] { return !g.r().visit.active(); });
    check(g.t.chest(g.house.house)->stock[good] == 1 && !g.r().possessions[good],
          "brought goods through the house door");
  } else {
    check(g.r().agreement.personal() && g.r().job == gathering(good) && g.r().agreement.good == good &&
              g.w.sight[0].at(g.w.objects[g.r().workplace].p) == 2,
          "forage for the right shortage at a visible source");
    g.until([&] { return g.r().outings == 1; }, 35);
    check(g.logged(Entry::Gathered), "finished foraging before crediting the bag");
  }
  check(g.house.coins == cash && g.t.balance(g.side, good) == stock && !g.logged(Entry::Studied),
        "closed household used its own supplies");
  g.mirror();
}

void neighbour() {
  Daily g;
  auto& customer = g.book.families[1 - g.adult.family];
  customer.firewood = 0;
  g.side.stock[1] = 54;
  int cash = customer.coins;
  g.release();
  const auto contract = g.r().agreement;
  check(contract.pact == Pact::Household && contract.client == customer.id &&
            customer.held == contract.coins && !customer.firewood, "neighbour ordered fuel");
  g.until([&] { return g.logged(Entry::Supplied); }, 33);
  check(!customer.held && customer.coins == cash - contract.coins && customer.firewood == contract.quota &&
            g.r().earned == contract.coins && g.side.stock[1] == 54,
        "private commission solved the need through real delivery");
  g.mirror();
}

void repair() {
  Daily g;
  auto& home = g.w.objects[g.house.house];
  auto& other = g.w.objects[g.book.families[1 - g.adult.family].house];
  home.hp -= 3;
  other.hp -= 10;
  g.send({Verb::Target, 0, other.id, {}, {g.book.adults[1].id}});
  g.release();
  check(g.r().job == Job::Build && g.r().workplace == home.id && g.r().agreement.publicWork(),
        "took a funded repair shift on a damaged home");
  g.until([&] { return home.hp == home.maxHp; });
  check(g.logged(Entry::Repaired), "repair occurred on site");
}

void explore() {
  Daily g;
  const auto& resident = g.t.adults[2];
  auto& family = g.book.families[resident.family];
  family.policy.trade = Shopping::Closed;
  const auto& unit = g.w.objects[resident.id];
  const auto origin = unit.p;
  g.send({Verb::Release, 0, 0, {}, {resident.id}});
  g.step(tickRate);
  check(resident.job == Job::Explore && resident.agreement.personal() &&
            unit.order.task == Task::Move && g.w.sight[0].at(unit.order.p) != 2,
        "voluntary trip points beyond current sight");
  g.step(tickRate);
  check(distance(origin, unit.p) > .1f && !resident.outings && !g.logged(Entry::Scouted),
        "the scouting walk started without claiming a result");
  g.send({Verb::FieldOrder, int(FieldOrder::Move), 0, g.side.capital + Point{4, -2}, {resident.id}});
  check(!resident.agreement.active() && !resident.outings && !unit.travelBonus,
        "player overrode the trip, with no reward");
  g.mirror();
}

void protectedChoices() {
  Daily held;
  held.step(5 * tickRate);
  check(!held.r().agreement.active() && held.u.order.task == Task::Guard, "held worker stayed under orders");
  held.set(Job::Stone);
  held.step(tickRate);
  check(held.r().job == Job::Stone && held.r().agreement.publicWork(), "respected explicit assignment");
  Daily urgent;
  urgent.side.warning = urgent.w.tick;
  urgent.release();
  check(!isLesson(urgent.r()) && urgent.r().agreement.publicWork(), "raid memory took precedence");
  Daily capped;
  capped.w.config.skills.total = 1;
  capped.adult.skills.rank[int(Skill::Gathering)] = 1;
  capped.release();
  check(!isLesson(capped.r()) && capped.r().skills.valid(capped.w.config.skills),
        "paid practice respects the skill cap");
}
} // namespace

int main() {
  const uint64_t first = dayAtWork();
  check(first == dayAtWork(), "same inputs replay personal choices");
  cancelledLesson(false);
  cancelledLesson(true);
  provisions(Resource::Food, false);
  provisions(Resource::Wood, false);
  provisions(Resource::Wood, true);
  neighbour();
  repair();
  explore();
  protectedChoices();
  std::puts("Household errands, paid lessons, daily choices, interruptions and replay passed.");
}
