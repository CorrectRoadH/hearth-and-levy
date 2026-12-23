#include "parting.hpp"
#include "rts/session.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace battle::rts;
using namespace std::chrono_literals;
namespace {
void check(bool ok, const char *message) {
  if (ok)
    return;
  std::fprintf(stderr, "War network: %s\n", message);
  std::exit(1);
}
constexpr int duration = 740 * tickRate;
void privateView(const Session &s) {
  const auto &w = *s.world;
  const auto &t = *s.ledger();
  check(!w.sides[0].base && w.sides[0].stock == Stock{} && !w.sides[0].ore, "foreign ledger leaked");
  for (int id : w.actors) {
    const auto &u = w.objects[id];
    if (u.owner == 0)
      check(!t.find(id) && !u.load && w.sight[1].at(u.p) == 2, "foreign unit leaked through fog");
  }
}

// In the treaty match the host delegates, the guest considers the actual
// demand, and both towns leave their markets running. No scripted shortages.
struct Settlement {
  WarNotice offer;
  int before = 0, atHome = 0, loaded = 0, returned = 0, received = 0;
  std::vector<int> envoys;
  bool accepted = false;
  struct Reservation {
    int ticket, logs;
    Entry receipt;
  };
  std::vector<Reservation> held;
  int consumed = 0, tradeAndWork = 0;

  int domesticStock(const TownView &t, const World &w) {
    const int stock = t.balance(w.sides[0], offer.good);
    if (offer.good != Resource::Wood)
      return stock;
    // A workshop can reserve timber during the journey. Only a matching
    // job completion consumes it permanently. Cancelled jobs owe a refund.
    for (const auto &entry : t.history) {
      if (entry.tick != w.tick)
        continue;
      for (const auto &job : held)
        if (entry.ticket == job.ticket && entry.reason == job.receipt)
          consumed += job.logs;
      // Keep independent receipts after the opening balance separate
      // from the envoy's Recovered entries, even on the delivery tick.
      if (entry.tick > offer.tick && entry.good == offer.good) {
        if (entry.reason == Entry::Stored || entry.reason == Entry::Imported)
          tradeAndWork += entry.quantity;
        if (entry.reason == Entry::Materials)
          tradeAndWork -= entry.quantity;
      }
    }
    held.clear();
    int reserved = 0;
    for (const auto &r : t.adults) {
      const auto &a = r.agreement;
      const int logs = a.wood + a.craft.inputs[Resource::Wood];
      if (!a.active() || !logs)
        continue;
      Entry receipt;
      switch (r.job) {
      case Job::Cook: receipt = Entry::Cooked; break;
      case Job::Smith: receipt = Entry::Forged; break;
      case Job::Archer: receipt = Entry::Equipped; break;
      case Job::Weave: receipt = Entry::Dyed; break;
      case Job::Tan: receipt = Entry::Tanned; break;
      default: check(false, "unknown use of reserved timber"); continue;
      }
      const int expected = r.job == Job::Archer ? bowTimber : r.job == Job::Smith ? 2 : 1;
      check(a.ticket && logs == expected, "invalid timber reservation");
      held.push_back({a.ticket, logs, receipt});
      reserved += logs;
    }
    return stock + reserved + consumed - tradeAndWork;
  }

  bool waiting(const Session &s) const {
    // Pause just at the declaration so the guest can inspect and answer it.
    // Both orders and this marker share one ordered loopback connection.
    return offer.tick && s.world->tick == offer.tick &&
           (s.chat.empty() || s.chat.back().slot != 1 || s.chat.back().text != "Terms sent");
  }

  void defend(Session &s) {
    auto &w = *s.world;
    auto &t = *s.ledger();
    const auto &war = t.war;
    check(war.policy == WarPolicy::Consult && !war.declarations && !war.pledged && !war.carried,
          "foreign council state in defender view");
    if (!offer.tick) {
      offer = war.incoming[0];
      if (!offer.tick)
        return;
      before = t.balance(w.sides[1], offer.good);
      check(offer.tick == w.tick && offer.secondsLeft(w.tick) && offer.quantity > 0 &&
                offer.quantity <= WarCouncil::termsLimit && before >= offer.quantity,
            "no affordable live offer");
      Command pay{Verb::War, int(WarOrder::Settle), 0};
      pay.serial = offer.tick;
      s.command(pay);
      s.command(pay); // Duplicate confirmation must never debit the town twice.
      s.say("Terms sent");
      return;
    }
    check(!war.threatened(), "incoming declaration survived settlement");
    const auto &terms = war.treaties[0];
    check(terms.good == offer.good && terms.quantity == offer.quantity &&
              terms.until == offer.tick + 2 * Community::day,
          "guest received no receipt or the wrong truce");
    if (terms.handover == Handover::Collected && !loaded)
      loaded = w.tick;
    check(terms.handover == (loaded ? Handover::Collected : Handover::Reserved),
          "guest handover status regressed");
    if (!accepted) {
      int receipts = 0;
      for (const auto &entry : t.history)
        if (entry.reason == Entry::PeaceTerms && entry.tick == offer.tick && entry.good == offer.good)
          receipts += entry.quantity;
      check(s.status == "Those terms have expired." && receipts == offer.quantity &&
                t.balance(w.sides[1], offer.good) == before - offer.quantity,
            "missing or duplicate charge in guest ledger");
      accepted = true;
    }
  }

  void collect(Session &s) {
    auto &w = *s.world;
    auto &t = *s.ledger();
    auto &c = t.war;
    if (!offer.tick) {
      if (!c.declared())
        return;
      check(c.policy == WarPolicy::Delegate && c.rival == 1 && c.cause() &&
                c.cause()->majority(int(t.families.size())),
            "no public mandate for these terms");
      offer = {c.reason, c.since, std::min(c.cause()->shortage(), WarCouncil::termsLimit)};
      before = t.balance(w.sides[1], c.reason);
      atHome = domesticStock(t, w);
      check(!c.carried && !c.delivered && !c.pledged, "cargo before acceptance");
      return;
    }
    check(c.declarations == 1 && c.reason == offer.good && c.rival == 1, "truce or terms changed");
    if (!accepted) {
      check(c.stage == WarStage::Collect && t.balance(w.sides[1], c.reason) == before - offer.quantity,
            "host did not reserve exactly the agreed amount");
      accepted = true;
    }
    if (!returned){
      int actual=domesticStock(t,w);
      if(actual!=atHome+c.delivered){
        std::fprintf(stderr,"Treaty mismatch at %d first %d good %d domestic %d expected %d delivered %d stock %d\n",
                    w.tick,offer.tick,int(offer.good),actual,atHome,c.delivered,t.balance(w.sides[0],offer.good));
        for(auto& e:t.history)if(e.tick==w.tick)
          std::fprintf(stderr,"entry reason %d quantity %d good %d ticket %d resident %d\n",
                       int(e.reason),e.quantity,int(e.good),e.ticket,e.resident);
      }
      check(actual == atHome + c.delivered, "treasury credited before delivery");
    }
    int cargo = 0, count = 0;
    for (const auto &r : t.adults) {
      if (r.post.duty != Duty::Expedition)
        continue;
      const auto &u = w.objects[r.id];
      check(u.active() && u.order.passage == 1 && !u.enemy && r.post.spoils <= WarCouncil::carryLimit,
            "envoy fought or exceeded carrying capacity");
      if (c.stage == WarStage::Return && !loaded) {
        check(distance(u.p, c.objective) <= spec(c.site).radius + 1.55f, "collection away from store");
        envoys.push_back(r.id);
      }
      ++count;
      cargo += r.post.spoils;
    }
    check(c.away == count && cargo == c.carried && c.pledged + c.carried + c.delivered == offer.quantity,
          "unaccounted treaty goods");
    if (c.delivered != received) {
      for (const auto &entry : t.history) {
        if (entry.tick != w.tick || entry.reason != Entry::Recovered)
          continue;
        check(entry.good == c.reason && std::erase(envoys, entry.resident) == 1,
              "wrong or duplicate courier");
        const auto &u = w.objects[entry.resident];
        const int storeId = w.nearestStore(0, u.p);
        check(storeId && distance(u.p, w.objects[storeId].p) <= w.objects[storeId].radius() + 1.55f,
              "cargo credited away from a home store");
        received += entry.quantity;
      }
      check(received == c.delivered, "unreceipted home delivery");
    }
    if (c.stage == WarStage::Collect) {
      check(!loaded && !c.delivered && !c.carried &&
                count == (offer.quantity + WarCouncil::carryLimit - 1) / WarCouncil::carryLimit,
            "wrong convoy or early cargo");
    } else if (c.stage == WarStage::Return) {
      check(!c.pledged && c.outcome == WarOutcome::Treaty && cargo > 0, "return without goods");
      if (!loaded) {
        check(cargo == offer.quantity && !c.delivered, "instant transfer at pickup");
        loaded = w.tick;
      }
    } else {
      check(c.stage == WarStage::Recover && loaded && !count && !c.pledged && envoys.empty() &&
                c.outcome == WarOutcome::Treaty && c.delivered == offer.quantity,
            "couriers failed to bring the agreed cargo home");
      if (!returned)
        returned = w.tick;
    }
  }

  void finish(const Session &s, bool host) const {
    check(accepted && offer.tick && s.world->tick >= offer.tick + 2 * Community::day, "unfinished truce");
    if (host) {
      check(loaded > offer.tick && returned > loaded && !s.world->sides[0].slain &&
                !s.world->sides[1].slain,
            "missing physical journey or casualties under safe passage");
      std::printf("Host demand %d, collected %d, delivered %d, amount %d.\n", offer.tick, loaded, returned,
                  offer.quantity);
    } else {
      check(loaded > offer.tick && !s.ledger()->war.treaties[0].secondsLeft(s.world->tick),
            "guest missed collection or expiry");
      check(s.verified == unsigned(s.world->tick + 1), "skipped a private treaty snapshot");
      std::printf("Guest reserved %d of %d at %d, %u private views.\n", offer.quantity, before, offer.tick,
                  s.verified);
    }
  }
};

struct Report {
  Settlement treaty;
  bool ready = false, ordered = false, started = false, scarcity = false, scout = false, muster = false,
       march = false, warning = false;
  bool archery = false, combat = false, recovered = false;
  int lastContact = -1;
  std::vector<int> engaged;
  int initial = 0, peak = 0, incoming = -1, first = -1, largest = 0, retained = 0, shotCount = 0,
      changed = -1;
  void update(Session &s, bool host, bool settle) {
    if (!host && s.mode == Mode::Guest && !ready) {
      check(s.local == 1 && s.settings.map == Map::Frontier && s.settings.limit == 200,
            "lobby configuration");
      auto profile = s.settings.slots[1];
      profile.ready = true;
      s.ready(profile);
      ready = true;
    }
    if (!s.world || !s.ledger() || s.ledger()->adults.empty() || s.world->tick == changed)
      return;
    auto &w = *s.world;
    changed = w.tick;
    auto &t = *s.ledger();
    auto &war = t.war;
    if (!started) {
      check(t.adults.size() == 64 && t.families.size() == 32, "founding families");
      check(!w.count(s.local, Kind::Guard) && !w.count(s.local, Kind::Bowman), "free troops");
      started = true;
      initial = t.armoury[Resource::Sword];
      if (settle) {
        check(war.policy == WarPolicy::Consult && t.market.automatic, "unexpected starting policy");
        if (host)
          s.command({Verb::War, int(WarOrder::Delegate)});
      } else if (!host) {
        // A human guest delegates one standing policy. No resource edits,
        // spawned troops, attack orders or knowledge of the opposing start.
        check(war.policy == WarPolicy::Consult && !w.sides[0].base, "guest default policy or fog");
        s.command({Verb::TradePolicy, 0});
        s.command({Verb::War, int(WarOrder::Delegate)});
      }
    }
    if (!host)
      privateView(s);
    if (settle) {
      if (host)
        treaty.collect(s);
      else
        treaty.defend(s);
      return;
    }
    if (host) {
      check(war.policy == WarPolicy::Consult && !war.declarations, "guest changed host war mandate");
      if (war.incoming[1].tick) {
        if (incoming < 0)
          incoming = war.incoming[1].tick;
        check(warIndex(war.incoming[1].good) >= 0, "no cause in declaration");
        warning = true;
      }
    } else {
      ordered |= war.policy == WarPolicy::Delegate && !t.market.automatic;
      if (auto *d = war.cause(); d && d->majority(int(t.families.size())))
        scarcity = true;
      scout |= war.stage == WarStage::Scout;
      if (war.stage == WarStage::Muster) {
        check(ordered && scarcity && war.rival == 0 && war.sent >= WarCouncil::minimumForce,
              "unapproved or unscouted muster");
        if (first < 0)
          first = war.since;
        if (war.sent > largest) {
          largest = war.sent;
          retained = war.ready;
        }
        muster = true;
      }
      march |= war.stage == WarStage::March;
      recovered |= march && war.stage == WarStage::Recover;
    }
    int targeting = 0;
    for (int id : w.actors) {
      auto &u = w.objects[id];
      if (u.active() && military(u.kind) && u.swing >= 0)
        ++targeting;
    }
    peak = std::max(peak, targeting);
    for (auto &arrow : w.missiles)
      if (!arrow.tower && arrow.owner == 1) {
        archery = true;
        if (arrow.start == w.tick)
          ++shotCount;
      }
    // The declaration ends as soon as the column turns round. A casualty
    // on the way out still belongs to this battle. Require a real fighter
    // seen by the defender during the declaration, never an unrelated death.
    if (war.declared() || war.threatened()) {
      lastContact = w.tick;
      for (int id : w.actors) {
        const auto &u = w.objects[id];
        if (u.owner == 1 && military(u.kind) &&
            (host ? w.sight[0].at(u.p) == 2 : t.find(id) && t.find(id)->post.duty == Duty::Expedition) &&
            std::ranges::find(engaged, id) == engaged.end())
          engaged.push_back(id);
      }
    }
    if (lastContact > 0 && w.tick - lastContact <= 12 * tickRate)
      for (int id : w.remains) {
        const auto &fallen = w.objects[id];
        if (fallen.killed != w.tick || !military(fallen.kind)) continue;
        if (std::ranges::find(engaged, id) != engaged.end() ||
            (fallen.owner == 0 && lastContact == w.tick))
          combat = true;
      }
  }
  void finish(Session &s, bool host) {
    auto &w = *s.world;
    std::printf("%s tick %d, initial swords %d, war at %d, peak active swings %d, shots %d, largest %d, "
                "retained %d, snapshots %u.\n",
                host ? "Host" : "Guest", w.tick, initial, (host ? incoming : first) / tickRate, peak,
                shotCount, largest, retained, s.verified);
    if(!combat||!archery)std::fprintf(stderr,"Combat %d archery %d casualties %d %d declared %d outcome %d\n",
          int(combat),int(archery),w.sides[0].slain,w.sides[1].slain,s.ledger()->war.declarations,int(s.ledger()->war.outcome));
    check(started && combat && archery, "expected combat and real arrow flights");
    if (host) {
      check(warning && incoming > 0 && s.ledger()->raidTick >= 0, "defender not warned");
      check(w.sides[0].slain + w.sides[1].slain > 0, "no casualties");
    } else {
      check(ordered && scarcity && scout && muster && march && recovered && largest >= 6 && retained > 0,
            "incomplete delegated campaign");
      check(s.verified == unsigned(w.tick + 1), "skipped a private town snapshot");
    }
  }
};
} // namespace
int main(int argc, char **argv) {
  const bool settle = argc > 1 && std::string_view(argv[1]) == "--settle";
  if (settle) {
    --argc;
    ++argv;
  }
  bool both = argc == 1;
  check(both ||
            (argc == 3 && (std::string_view(argv[1]) == "host" || std::string_view(argv[1]) == "guest")),
        "usage: test_war_network [--settle] [host 0 | guest PORT]");
  bool server = both || std::string_view(argv[1]) == "host", client = both || !server;
  Session h, g;
  if (server) {
    check(h.host(0, true), "listen");
    h.settings.map = Map::Frontier;
    h.settings.seed = settle ? 912 : 913;
    h.settings.limit = 200;
    h.settings.slots[1].seat = Seat::Open;
    std::printf("LISTENING %d\n", h.port());
    std::fflush(stdout);
  }
  if (client)
    check(g.join("127.0.0.1:" + std::to_string(both ? h.port() : std::atoi(argv[2])), "Neighbour",
                 Faction::Rome),
          "connect");
  Report hostReport, guestReport;
  auto done = [&](Session &s) {
    const int declaration = (s.authority() ? hostReport : guestReport).treaty.offer.tick;
    const int end = declaration ? declaration + 2 * Community::day : duration;
    return s.world && (s.world->tick >= end || s.world->finished());
  };
  auto until = std::chrono::steady_clock::now() + 120s;
  while (std::chrono::steady_clock::now() < until) {
    if (server) {
      h.update(h.world && !done(h) && !hostReport.treaty.waiting(h) && !h.crowded() ? 1. / tickRate : 0.);
      check(h.online(), "host disconnected");
      if (!h.world && h.settings.slots[1].seat == Seat::Human && h.settings.slots[1].ready)
        check(h.start(), "begin");
      if (h.world)
        check(h.settings.slots[1].seat == Seat::Human, "guest dropped");
      hostReport.update(h, true, settle);
    }
    if (client) {
      g.update(0.);
      check(g.online(), g.status.c_str());
      guestReport.update(g, false, settle);
    }
    if ((!server || done(h)) && (!client || done(g))) {
      if (settle) {
        if (server)
          hostReport.treaty.finish(h, true);
        if (client)
          guestReport.treaty.finish(g, false);
        if (both)
          check(hostReport.treaty.offer == guestReport.treaty.offer, "clients disagree on terms");
      } else {
        if (server)
          hostReport.finish(h, true);
        if (client)
          guestReport.finish(g, false);
        if (both)
          check(hostReport.incoming == guestReport.first, "clients disagree on declaration tick");
      }
      if (!both && server)
        outlastGuest(h);
      return 0;
    }
    if ((server && !h.world) || (client && !g.world))
      std::this_thread::sleep_for(1ms);
    else if (!both && server && h.world->tick % 10 == 0)
      std::this_thread::sleep_for(1ms);
    else if (!both)
      std::this_thread::yield();
  }
  check(false, "deadline");
}
