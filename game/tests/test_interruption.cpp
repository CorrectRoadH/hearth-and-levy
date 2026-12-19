#include "council_fixture.hpp"

using namespace council_test;
namespace {
struct Orders : CouncilGame {
  Orders() { keepBystanders = true; }
  Command order(int who) const {
    return {Verb::FieldOrder, int(FieldOrder::Move), 0, side.capital + Point{6, -4}, {who}};
  }
  void move(int who = 0) {
    if (!who) who = id;
    const auto& person = *t.find(who);
    const auto& body = w.objects[who];
    const int inside = body.inside;
    const int now = w.tick;
    send(transmitted(order(who)));
    check(w.tick == now && !body.inside && body.order.task == Task::Move &&
              body.pending.empty() && !body.load && !body.enemy && body.tradePartner < 0 &&
              !body.travelBonus && !person.workplace && person.deliverySince < 0 &&
              !person.fitting && !person.agreement.active() && !person.visit.active() &&
              !person.freeUntil && person.preference == Job::Auto,
          "move takes over immediately");
    if (inside) {
      const auto& occupants = w.objects[inside].sheltered;
      check(std::ranges::find(occupants, who) == occupants.end(), "old building still lists this resident");
    }
    if (!military(body.kind))
      check(body.kind == Worker && person.job == Job::Auto && person.choice == Job::Auto,
            "interrupted worker retained a job");
  }
  void atStore() {
    auto& b = w.objects[side.base];
    u.p = u.prev = b.p + Point{0, -b.radius() - .8f};
    w.rebuild();
  }
};

void privateLoad() {
  Orders g;
  g.personal(Job::Timber);
  g.until([&] { return g.u.load == 3; });
  int wood = g.side.stock[1];
  const auto old = g.r();
  auto mixed = g.order(g.id);
  mixed.ids.push_back(g.host.view(1).adults.front().id);
  check(!g.host.request(0, mixed).empty() && old == g.r() && g.u.load == 3, "invalid group had side effects");
  const auto origin = g.u.p;
  g.move();
  g.move();
  g.step(tickRate);
  check(distance(origin, g.u.p) > .1f && g.r().possessions[Resource::Wood] == 3 &&
            g.side.stock[1] == wood && !g.r().outings && !g.r().earned && g.logged(Entry::Gathered),
        "private cut belongs to collector without completing outing");
  g.mirror();
}

void publicLoad(bool atStore) {
  Orders g;
  g.send({Verb::Charter, int(Charter::Wages)});
  g.side.stock[1] = 0;
  g.step(tickRate);
  check(g.e.kind == ErrandKind::Supply && g.e.good == Resource::Wood, "timber request");
  g.send(g.errand(g.id));
  g.until([&] { return g.u.load == 3; });
  check(g.t.heldCoins > g.e.reward, "shift and reward both held");
  if (atStore) {
    g.set(Job::Stone);
    check(g.r().agreement.stage == Delivery::Returning, "real return order");
    g.atStore();
  }
  g.move();
  g.move();
  check(!g.t.heldCoins && !g.e.active() && g.side.stock[3] == 100 && !g.r().earned &&
            !g.logged(Entry::BonusPaid) && !g.r().possessions[Resource::Wood] &&
            g.side.stock[1] == (atStore ? 3 : 0) && g.logged(atStore ? Entry::Salvaged : Entry::Lost),
        "distant public harvest cannot be banked, rewarded or kept by the worker");
  g.mirror();
}

void visits() {
  Orders g;
  g.step(tickRate);
  int home = g.family().house;
  auto provision = Command{Verb::Allocate, int(Resource::Stone), int(Allocation::ProvisionHome),
                           {}, {g.id, home}, false, 3};
  g.send(provision);
  g.until([&] { return g.r().visit.returning && g.u.load == 3; });
  check(g.side.stock[2] == 42 && g.t.reservedSpace(home) == 3, "projected visit cargo");
  g.move();
  check(g.side.stock[2] == 45 && !g.t.reservedSpace(home) && !g.t.chest(home)->used() &&
            !g.r().possessions[Resource::Stone],
        "visit refund duplicated carried stock");
  g.personal(Job::Timber);
  g.until([&] { return g.u.load == 1; });
  g.send(provision);
  check(g.r().agreement.active() && g.r().visit.active() && g.u.load == 1, "queued errand behind gathering");
  g.move();
  check(g.r().possessions[Resource::Wood] == 1 && g.side.stock[2] == 45 && !g.t.reservedSpace(home),
        "queued visit swallowed the real load");
  g.mirror();
}

struct MarketTown : Orders {
  int market = spawn(Market, {0, -9});
  MarketTown() {
    spawn(Farm, {-8, -8});
    send({Verb::Charter, int(Charter::Wages)});
    send({Verb::Reserve, int(Resource::Wood), 125});
    step(tickRate);
  }
  void dispatch(Verb request, Resource good) {
    send({request, int(good), 5, {}, {market}});
    send({Verb::TradeOffice, int(TradeOrder::Appoint), id});
    set(Job::Trade);
    until([&] { return u.kind == Trader && u.load; });
  }
};

void commissioned() {
  MarketTown g;
  g.personal(Job::Auto);
  g.until([&] { return g.u.load && g.r().agreement.client; });
  auto a = g.r().agreement;
  auto* client = g.t.household(a.client);
  int load = g.u.load;
  check(client && client->held == a.coins && a.good == Resource::Wood, "funded private buyer");
  g.move();
  check(!client->held && client->coins == 18 && !client->firewood && g.r().possessions[a.good] == load &&
            !g.r().earned && !g.logged(Entry::Supplied),
        "unfulfilled commission passes neither goods nor money");
  g.mirror();
}

void postEscrow(bool buying, bool recalled) {
  MarketTown g;
  const auto original = g.host.exchange().stock;
  g.dispatch(buying ? Verb::Buy : Verb::Sell, buying ? Resource::Ore : Resource::Stone);
  check(g.host.exchange().stock != original && g.r().agreement.stage == (buying ? Delivery::Import : Delivery::Export),
        "post accepted outbound escrow");
  if (recalled) {
    g.stop();
    check(g.r().agreement.stage == Delivery::Returning && !g.r().agreement.progress, "outbound recall");
  }
  g.move();
  g.move();
  check(g.host.exchange().stock == original && g.side.stock[2] == 45 && g.side.stock[3] == 100 &&
            !g.t.heldCoins && !g.t.market.office.resident && !g.side.trips &&
            !g.r().earned && coins(g.w, g.host) == g.purse,
        "outbound funds and both reservations return exactly once");
  g.mirror();
}

void sellerEscrow() {
  MarketTown g;
  const int market = g.w.spawn(Market, 1, g.w.sides[1].capital + Point{0, -9});
  g.w.sight[0].reveal(g.w.objects[market].p, 7);
  const int stone = g.w.sides[1].stock[2];
  check(g.host.request(1, {Verb::Offer, int(Resource::Stone), 6, {}, {market}, false, 3}).empty(),
        "other town posts stone");
  int serial = g.t.market.listings[1].serial;
  g.send({Verb::TakeOffer, 1, serial, {}, {g.market}});
  g.set(Job::Trade);
  g.until([&] { return g.r().agreement.stage == Delivery::Import; });
  check(g.u.tradePartner == 1 && g.u.load == 18 && g.w.sides[1].stock[2] == stone - 6,
        "foreign stock and payment held");
  g.move();
  g.move();
  check(g.w.sides[1].stock[2] == stone && !g.host.view(1).market.listings[1].serial &&
            !g.w.sides[1].earned && !g.side.trips && g.side.stock[3] == 100 &&
            !g.t.heldCoins && coins(g.w, g.host) == g.purse,
        "seller got its shipment back without being paid");
  g.mirror();
}

void tradedLoad(bool atStore) {
  MarketTown g;
  g.dispatch(Verb::Buy, Resource::Ore);
  g.until([&] { return g.r().agreement.stage == Delivery::Returning; }, 46);
  int price = g.r().agreement.price * g.u.load;
  auto after = g.host.exchange().stock;
  check(g.r().agreement.progress && g.u.load == 5, "trade committed at the post");
  if (atStore) g.atStore();
  g.move();
  check(g.host.exchange().stock == after && g.side.ore == (atStore ? 5 : 0) &&
            g.side.stock[3] == 100 - price && !g.side.trips && !g.r().earned &&
            g.logged(atStore ? Entry::Salvaged : Entry::Lost) && coins(g.w, g.host) == g.purse,
        "completed sale cannot be unwound or credited remotely");
  g.mirror();
}

void fieldAndFlock() {
  Orders g;
  int farm = g.spawn(Farm, {-8, -8});
  g.spawn(Pasture, {0, 10});
  g.step(tickRate);
  auto seeds = g.t.granary;
  g.send({Verb::Target, 0, farm, {}, {g.id}});
  auto& plot = g.w.objects[farm].field;
  check(plot.sower == g.id && g.t.granary != seeds && g.t.heldMeals == 1, "reserved seed and food");
  g.move();
  check(!plot.sower && plot.empty() && seeds == g.t.granary && !g.t.heldMeals && !g.r().services,
        "field is available without planting or paying");
  g.set(Job::Shepherd);
  g.until([&] { return g.r().agreement.craft.animal != 0; });
  auto animal = std::ranges::find(g.w.sheep, g.r().agreement.craft.animal, &Sheep::id);
  check(animal != g.w.sheep.end() && animal->shearer == g.id, "sheep was reserved");
  g.move();
  check(!animal->shearer && animal->fleece == 100 && !g.t.textiles.shorn, "sheep released with fleece");
  g.mirror();
}

void smithAndTraining() {
  Orders g;
  int forge = g.spawn(Forge, {0, -9});
  int range = g.spawn(Range, {-9, -6});
  g.side.ore = 4;
  g.set(Job::Smith);
  g.until([&] { return g.u.inside == forge; });
  check(!g.side.ore && g.r().agreement.wood == 2, "forge reserved actual materials");
  int wood = g.side.stock[1] + 2;
  g.move();
  check(g.side.ore == 4 && g.side.stock[1] == wood && !g.t.armoury[Resource::Sword] && !g.t.heldMeals,
        "cancelled forge refunded inputs without a weapon");
  auto& resident = const_cast<Resident&>(g.r());
  resident.possessions[Resource::Bow] = 1;
  g.set(Job::Archer);
  g.until([&] { return g.u.inside == range; });
  check(g.r().agreement.issue.ownsWeapon() && !resident.possessions[Resource::Bow], "personal bow reserved");
  g.move();
  check(g.side.stock[1] == wood && !g.t.armoury[Resource::Sword] && resident.possessions[Resource::Bow] == 1 &&
            g.u.kind == Worker && !g.r().privateWeapon(),
        "training cancellation returned the privately owned bow and preserved timber");
  g.mirror();
}

void fitting(bool interruptMaker) {
  MarketTown g;
  g.spawn(Tailor, {6, -10});
  auto& stock = const_cast<TownView&>(g.t).textiles.stock;
  stock[Resource::Cloth] = 2;
  const auto& buyer = g.t.adults[2];
  const auto& family = g.t.families[buyer.family];
  using namespace battle::people;
  Style cut{Quality::Plain, Pattern::Solid, Dye::Flax, 1, bodyFor(g.w.personSeed(buyer.id))};
  g.send({Verb::Commission, int(battle::people::Slot::Shirt), 0, {}, {buyer.id}, false, 0, cut});
  g.set(Job::Tailor);
  g.until([&] { return buyer.fitting > 0; });
  const int before = family.coins + family.clothingHeld;
  check(g.r().agreement.ticket == buyer.fitting && !stock[Resource::Cloth] && family.clothingHeld,
        "tailoring price and materials held");
  g.move(interruptMaker ? g.id : buyer.id);
  check(!buyer.fitting && !family.clothingHeld && family.coins == before && !g.t.textiles.made &&
            stock[Resource::Cloth] == 2 && !g.r().agreement.active() && !g.t.heldCoins,
        "either side may leave the fitting without a stranded reservation");
  g.mirror();
}

// Start from the instant that an armed professional has already been sent.
// No artificial issue of a kit or adjustment of salary during the override.
void expedition(bool beforePickup, bool atStore) {
  Orders g;
  auto& t = const_cast<TownView&>(g.t);
  t.armoury[Resource::Sword] = 1;
  g.spawn(Barracks, {-9, -6});
  g.set(Job::Watch);
  g.until([&] { return g.u.kind == Guard; });
  auto& r = *t.find(g.id);
  auto& c = t.war;
  r.post = {Duty::Expedition};
  c.stage = WarStage::March;
  c.sent = 2;
  c.away = 1;
  c.reason = Resource::Wood;
  c.rival = 1;
  c.observed = 0;
  c.site = Town;
  c.objective = g.w.sides[1].capital;
  c.serial = c.since = g.w.tick;
  c.until = g.w.tick + Community::day;
  c.declarations = 1;
  g.w.sight[0].tiles[Vision::cell(c.objective)] = 1;
  auto& rival = const_cast<TownView&>(g.host.view(1));
  int wood = g.side.stock[1], theirs = g.w.sides[1].stock[1], nextPay = r.nextPay;
  if (beforePickup) {
    rival.war.incoming[0] = {c.reason, g.w.tick, 4};
    Command terms{Verb::War, int(WarOrder::Settle), 0};
    terms.serial = g.w.tick;
    check(g.host.request(1, terms).empty() && c.pledged == 4 && g.w.sides[1].stock[1] == theirs - 4,
          "defender reserved treaty goods");
  } else {
    c.stage = WarStage::Return;
    c.outcome = WarOutcome::Captured;
    c.carried = r.post.spoils = 4;
    g.w.sides[1].stock[1] -= 4;
    if (atStore) g.atStore();
  }
  g.move();
  g.move();
  check(g.u.kind == Guard && r.job == Job::Watch && r.nextPay == nextPay && !t.armoury[Resource::Sword] &&
            !c.away && !c.pledged && !c.carried && r.post.duty != Duty::Expedition && !r.post.spoils &&
            g.u.order.passage < 0, "guard remains equipped, no longer on campaign");
  if (beforePickup)
    check(g.w.sides[1].stock[1] == theirs && rival.war.treaties[0].handover == Handover::Refunded &&
              g.side.stock[1] == wood, "interrupted treaty released the defender's actual goods");
  else
    check(g.w.sides[1].stock[1] == theirs - 4 && c.delivered == (atStore ? 4 : 0) &&
              g.side.stock[1] == wood + c.delivered && g.logged(atStore ? Entry::Recovered : Entry::Lost),
          "spoils credited exactly once only at a friendly store");
  g.mirror();
}
} // namespace

int main() {
  privateLoad();
  publicLoad(false);
  publicLoad(true);
  visits();
  commissioned();
  postEscrow(false, false);
  postEscrow(true, false);
  postEscrow(false, true);
  postEscrow(true, true);
  sellerEscrow();
  tradedLoad(false);
  tradedLoad(true);
  fieldAndFlock();
  smithAndTraining();
  fitting(false);
  fitting(true);
  expedition(true, false);
  expedition(false, false);
  expedition(false, true);
  std::puts("Field orders displaced work, released reservations and kept ownership on both ledgers.");
}
