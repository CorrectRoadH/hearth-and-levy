#include "rts/hydrology.hpp"
#include "rts/session.hpp"
#include "town_fixture.hpp"
#include <chrono>
#include <thread>

using namespace town_test;
using namespace std::chrono_literals;

namespace {
// All four settlements begin on the ordinary Estuary map. Orders are
// issued against the sender's own view. The host is read only for checks.
struct Match {
  std::array<Session, players> seats;
  Session &host = seats[0];
  int connected = 1;
  static constexpr int harbour = 2;
  const World &world(int i) const { return *seats[i].world; }
  const TownView &town(int i) const { return *seats[i].ledger(); }

  void poll() {
    for (int i = 0; i < connected; ++i) {
      auto &s = seats[i];
      s.update(0);
      if (!s.online()) {
        std::fprintf(stderr, "Seat %td left: %s\n", &s - seats.data(), s.status.c_str());
        check(false, "lost an Estuary client");
      }
    }
  }
  void report() const {
    for (int i = 0; i < players; ++i) {
      const auto &s = seats[i];
      std::fprintf(stderr, "Seat %d mode %d tick %d views %u %s\n", i, int(s.mode),
                   s.world ? s.world->tick : -1, s.verified, s.status.c_str());
    }
  }
  template <class Ready> void wait(Ready ready) {
    const auto end = std::chrono::steady_clock::now() + 20s;
    while (!ready()) {
      poll();
      if (std::chrono::steady_clock::now() > end) {
        report();
        check(false, "loopback stalled");
      }
      std::this_thread::yield();
    }
  }
  Match() {
    static_assert(players == 4);
    check(host.host(0, true), "listen on an ephemeral loopback port");
    host.settings.map = Map::Estuary;
    host.settings.seed = 913;
    const auto address = "127.0.0.1:" + std::to_string(host.port());
    for (int i = 1; i < players; ++i) {
      host.settings.slots[i].seat = Seat::Open;
      check(seats[i].join(address, "Founder " + std::to_string(i), Faction(i % 3)), "connect guest");
      ++connected;
      wait([&] { return seats[i].mode == Mode::Guest; });
    }
    check(!host.start(), "started before all players were ready");
    for (int i = 1; i < players; ++i) {
      auto &s = seats[i];
      check(s.local == i, "guest seat did not match connection");
      auto player = s.settings.slots[i];
      player.ready = true;
      s.ready(player);
    }
    wait([&] {
      return std::ranges::all_of(host.settings.slots, [](const Slot &s) { return s.seat == Seat::Human && s.ready; });
    });
    check(host.start(), "start four towns");
    synchronize();
  }
  void synchronize() {
    wait([&] {
      for (int i = 1; i < players; ++i)
        if (!seats[i].world || !seats[i].verified || world(i).tick != world(0).tick)
          return false;
      return true;
    });
    for (int i = 1; i < players; ++i) {
      const auto &w = world(i);
      const auto &view = town(i);
      const auto &server = world(0);
      check(seats[i].verified == unsigned(w.tick) + 1, "snapshot skipped or repeated");
      check(w.config.map == Map::Estuary && w.config.seed == 913 && w.config.fog, "map options diverged");
      check(w.sides[i].stock == server.sides[i].stock && w.sides[i].base == server.sides[i].base &&
                w.sides[i].population == server.sides[i].population,
            "owner balances desynchronised");
      for (int other = 0; other < players; ++other) {
        if (i == other)
          continue;
        check(!w.sides[other].base && w.sides[other].stock == Stock{} && !w.sides[other].ore,
              "foreign treasury or seat revealed");
        check(view.borders[other].signedPact() == server.truce(i, other), "trade agreement missing");
        for (int third = 0; third < players; ++third)
          if (third != i)
            check(!w.truce(other, third), "foreign treaty disclosed");
      }
      for (const auto &r : view.adults) {
        const auto &remote = w.objects[r.id], &actual = server.objects[r.id];
        check(actual.owner == i && remote.owner == i && remote.load == actual.load &&
                  remote.cargo == actual.cargo &&
                  remote.inside == actual.inside && remote.afloat == actual.afloat &&
                  distance(remote.p, actual.p) < .02f,
              "resident position, hold or station disagreed");
      }
      for (int id : w.actors) {
        const auto &u = w.objects[id];
        if (u.owner != i)
          check(!u.load && u.cargo == Resource{} && !view.find(id) && w.sight[i].at(u.p) == 2,
                "foreign worker or cargo leaked");
      }
      for (const auto &boat : server.boats) {
        if (boat.owner == i) {
          const auto *seen = w.skiff(boat.port);
          check(seen && seen->crew == boat.crew && seen->stage == boat.stage && seen->cargo == boat.cargo &&
                    seen->trips == boat.trips && seen->landed == boat.landed && distance(seen->p, boat.p) < .02f,
                "skiff diverged from the host");
        } else {
          check(!w.skiff(boat.port), "foreign berth or private catch disclosed");
        }
      }
      for (const auto &boat : w.boats)
        if (boat.owner != i)
          check(!boat.port && !boat.trips && !boat.landed && boat.cargo <= 1 && w.sight[i].at(boat.p) == 2,
                "foreign skiff disclosed more than its visible silhouette");
    }
  }
  void step() {
    check(!host.world->finished(), "settlement ended early");
    poll();
    host.update(1. / tickRate);
    synchronize();
  }
  template <class Ready> void until(Ready ready, const char *why, int seconds = 6) {
    for (int left = seconds * tickRate; left && !ready(); --left)
      step();
    if (!ready()) {
      report();
      check(false, why);
    }
  }
  void council(int i, LeadershipOrder action, int target) {
    Command command{Verb::Leadership, int(action), target};
    command.serial = town(i).leader.serial;
    seats[i].command(command);
  }
  void pact(int i, bool sign) {
    Command command{Verb::Relations, int(Relations::FreeTrade), i ^ 1};
    command.rate = sign;
    seats[i].command(command);
  }
  void diplomacy() {
    until([&] {
      for (int i = 0; i < players; ++i)
        if (!std::ranges::any_of(town(i).adults, [](const Resident &r) { return r.agreement.active(); }))
          return false;
      return true;
    }, "founders never started work");
    std::array<int, players> leaders{}, tickets{};
    for (int i = 0; i < players; ++i) {
      const auto &r = *std::ranges::find_if(town(i).adults, [](const Resident &p) { return p.agreement.active(); });
      leaders[i] = r.id;
      tickets[i] = r.agreement.ticket;
      council(i, LeadershipOrder::Appoint, r.id);
      if (!(i % 2))
        pact(i, true);
    }
    until([&] {
      for (int i = 0; i < players; ++i)
        if (town(i).leader.resident != leaders[i] || (i % 2 && !town(i).borders[i ^ 1].invited))
          return false;
      return true;
    }, "appointments or proposals missing");
    constexpr std::array goals{TownGoal::Housing, TownGoal::Food, TownGoal::Trade, TownGoal::Defence};
    for (int i = 0; i < players; ++i) {
      check(!world(i).truce(i, i ^ 1), "unanswered invitation became a truce");
      check(town(i).find(leaders[i])->agreement.ticket == tickets[i], "appointment dropped a live contract");
      council(i, LeadershipOrder::Goal, int(goals[i]));
      if (i % 2)
        pact(i, true);
    }
    until([&] {
      for (int i = 0; i < players; ++i)
        if (town(i).leader.goal != goals[i] || !town(i).borders[i ^ 1].signedPact())
          return false;
      return true;
    }, "goals or reciprocal pacts did not arrive");
    for (int i = 0; i < players; ++i) {
      check(town(i).leader.current == goals[i] && town(i).leader.reason == GoalReason::Directed &&
                town(i).find(leaders[i])->agreement.ticket == tickets[i], "goal replaced active work");
      check(!world(i).enemy(i, i ^ 1) && world(i).enemy(i, i ^ 2), "pact changed a third seat");
      check(!world(i).sight[i].at(world(0).sides[i ^ 1].capital), "agreement granted foreign vision");
    }
    council(1, LeadershipOrder::Appoint, leaders[2]);
    seats[1].command({Verb::FieldOrder, int(FieldOrder::Halt), 0, {}, {leaders[2]}});
    until([&] { return seats[1].status == "Choose residents under your command."; },
          "guest could interrupt a rival");
    check(town(1).leader.resident == leaders[1] && town(2).find(leaders[2])->agreement.ticket == tickets[2],
          "foreign office or interruption changed a private contract");
    pact(1, false);
    until([&] { return !town(0).borders[1].signedPact() && !town(1).borders[0].signedPact(); },
          "pact withdrawal did not reach both signatories");
    check(world(0).truce(2, 3) && !world(0).truce(0, 1), "one withdrawal dissolved both pairs");
  }
  void exchange() {
    constexpr int seller = harbour, buyer = harbour + 1;
    constexpr int units = 4, rate = 3;
    const auto &origin = world(seller), &destination = world(buyer);
    const auto &source = town(seller), &recipient = town(buyer);
    seats[buyer].command({Verb::TradePolicy, 0});
    until([&] {
      return source.market.open && recipient.market.open && !recipient.market.automatic &&
             source.granary[Resource::Fish] >= units;
    }, "towns did not open markets with fish to sell", 180);
    const int from = origin.nearest(seller, origin.sides[seller].capital, Market);
    const int to = destination.nearest(buyer, destination.sides[buyer].capital, Market);
    check(from && to && !destination.valid(from), "partner acquired sight of seller's market");

    // Only the partner can see this offer. Withdrawing it releases the
    // actual catch and invalidates the buyer's old copy of the quote.
    const auto &offer = source.market.listings[seller];
    const auto &quote = recipient.market.listings[seller];
    const int pantry = source.granary[Resource::Fish];
    Command sale{Verb::Offer, int(Resource::Fish), units, {}, {from}, false, rate};
    seats[seller].command(sale);
    until([&] { return offer.serial && quote == offer; }, "partner did not receive the quote");
    check(offer.market == from && offer.good == Resource::Fish && offer.quantity == units &&
              offer.price == rate && source.granary[Resource::Fish] == pantry - units &&
              !town(0).market.listings[seller].serial && !town(1).market.listings[seller].serial &&
              !destination.valid(from),
          "sale advert was incorrect, public, unreserved or revealed the market");
    const int stale = offer.serial;
    seats[seller].command({Verb::Withdraw, 0, stale, {}, {from}});
    until([&] { return !offer.serial && !quote.serial; }, "withdrawn quote remained visible");
    check(source.granary[Resource::Fish] == pantry, "withdrawn catch missing from pantry");
    seats[seller].command(sale);
    until([&] { return offer.serial && offer.serial != stale && quote == offer; }, "relisting stale");
    seats[buyer].command({Verb::TakeOffer, seller, stale, {}, {to}});
    until([&] { return seats[buyer].status == "The seller has changed that offer."; },
          "previous quote could buy a relisted lot");
    check(offer.serial && !recipient.market.request.quantity, "stale quote claimed a shipment");

    seats[buyer].command({Verb::TakeOffer, seller, quote.serial, {}, {to}});
    seats[buyer].command({Verb::Assign, int(Job::Trade), 0, {}, {recipient.adults[3].id}});
    int carrier = 0;
    until([&] {
      for (const auto &r : recipient.adults)
        if (r.agreement.partner == seller && r.agreement.stage == Delivery::Import)
          carrier = r.id;
      return carrier != 0;
    }, "no physical shipment", 100);
    auto cart = [&]() -> const Object & { return destination.objects[carrier]; };
    auto logged = [&](const TownView &t, Entry reason) {
      return std::ranges::count_if(t.history, [=](const Statement &s) {
        return s.reason == reason && s.good == Resource::Fish && s.quantity == units && s.coins == units * rate;
      });
    };
    check(cart().cargo == Resource::Gold && cart().load == units * rate &&
              !offer.serial && !quote.serial && !recipient.market.request.quantity &&
              !logged(source, Entry::Exported) && !logged(recipient, Entry::Imported),
          "outbound payment, quote reservation or accounting did not match");
    until([&] { return logged(source, Entry::Exported) == 1; }, "cart never paid the seller", 360);
    check(cart().cargo == Resource::Fish && cart().load == units && !logged(recipient, Entry::Imported) &&
              origin.valid(carrier) && !origin.objects[carrier].load,
          "arrival failed to load the catch, exposed its contents or credited it early");
    until([&] { return logged(recipient, Entry::Imported) == 1; }, "cart never reached buyer", 360);
    check(!cart().load, "cart duplicated the delivery");
    std::printf("Seat %d paid %d coins and brought home %d fish at tick %d. %u views per guest.\n",
                buyer, units * rate, units, origin.tick, seats[buyer].verified);
  }
  void fishing() {
    // Survey the west bank from the third founding camp, using the
    // same visible-site lookup and project commands as the player.
    constexpr int seat = harbour, neighbour = harbour + 1;
    auto &owner = seats[seat];
    const auto &t = town(seat);
    const auto &w = world(seat);
    const int builder = t.adults.back().id;
    const Point survey{-32, 78}, pier{-28, 78};
    owner.command({Verb::FieldOrder, int(FieldOrder::Move), 0, survey, {builder}});
    owner.command({Verb::Assign, int(Job::Timber), 0, {}, {t.adults[2].id, t.adults[3].id}});
    owner.command({Verb::TradePolicy, 0});
    owner.command({Verb::Charter, int(Charter::Wages)});
    until([&] { return t.find(builder)->directed; }, "guest movement not acknowledged");
    std::optional<Point> bank;
    until([&] {
      if (distance(w.objects[builder].p, survey) > 4 || !w.sides[seat].canPay(spec(Wharf).cost))
        return false;
      bank = wharfSite(w, seat, pier, 8);
      return bank.has_value();
    }, "guest could not survey and fund a landing", 60);
    owner.command({Verb::Project, int(Wharf), 0, *bank});
    int port = 0;
    until([&] {
      for (int id : w.structures) {
        const auto &b = w.objects[id];
        if (b.owner == seat && b.kind == Wharf && distance(b.p, *bank) < .02f)
          port = id;
      }
      return port != 0;
    }, "funded landing missing");
    check(!w.objects[port].complete() && !w.skiff(port), "instant wharf or free skiff");
    owner.command({Verb::FieldOrder, int(FieldOrder::Release), 0, {}, {builder}});
    owner.command({Verb::Target, 0, port, {}, {builder}});
    until([&] {
      const auto &r = *t.find(builder);
      return r.job == Job::Build && r.workplace == port && r.agreement.active();
    }, "guest could not build the surveyed wharf");
    until([&] { return w.objects[port].complete() && w.sides[seat].stock[1] >= Skiff::timber; },
          "crew did not finish the wharf", 80);
    Command launch{Verb::Fishery, int(Fishery::Launch), port};
    seats[neighbour].command(launch);
    until([&] { return seats[neighbour].status == "Choose your own completed wharf."; },
          "foreign launch was not refused");
    check(!world(0).skiff(port) && !w.skiff(port), "pact let a foreign player spend town timber");
    owner.command(launch);
    owner.command({Verb::Assign, int(Job::Fish), 0, {}, {builder}});
    until([&] { return w.skiff(port) && w.skiff(port)->crew && t.find(builder)->choice == Job::Fish; },
          "guest fishery appointment missing", 70);
    check(w.skiff(port)->crew == builder, "an available appointed fisher lost the berth");
    until([&] { return w.skiff(port)->afloat(); }, "crew did not launch", 90);
    // A later shift may legitimately take over before the hull is
    // finished. Follow the contract that actually sails.
    const int crew = w.skiff(port)->crew;
    check(w.objects[crew].afloat && t.find(crew)->job == Job::Fish && t.find(crew)->agreement.publicWork() &&
              !w.skiff(port)->trips && !t.granary[Resource::Fish],
          "crew left without a contract or was credited early");
    until([&] { return w.skiff(port)->stage == Sailing::Inward; }, "crew never returned", 90);
    const int haul = w.skiff(port)->cargo;
    check(haul >= 6 && haul <= Skiff::capacity && !t.granary[Resource::Fish],
          "catch disappeared or was usable at sea");
    until([&] { return w.skiff(port)->trips == 1; }, "guest did not land the catch", 90);
    int fish = t.granary[Resource::Fish];
    for (const auto &r : t.adults)
      if (r.job == Job::Cook)
        fish += r.agreement.craft.inputs[Resource::Fish];
    check(fish == haul && !w.skiff(port)->cargo && w.skiff(port)->landed == haul &&
              !w.objects[crew].afloat && !world(neighbour).valid(crew) &&
              std::ranges::any_of(t.history, [&](const Statement &entry) {
                return entry.reason == Entry::Landed && entry.good == Resource::Fish && entry.quantity == haul;
              }), "catch or crew missing from guest ledger");
    std::printf("Seat %d landed %d fish at tick %d. All guests received %u private views.\n",
                seat, haul, w.tick, owner.verified);
  }
};
} // namespace

int main() {
  Match game;
  game.diplomacy();
  game.fishing();
  game.exchange();
  std::puts("Four Estuary settlements agreed independent trade pacts and resident goals.");
}
