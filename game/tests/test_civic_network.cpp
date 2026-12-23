#include "rts/session.hpp"
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

using namespace battle::rts;
using namespace std::chrono_literals;
namespace {
void check(bool ok, std::string_view why) {
  if (ok)
    return;
  std::fprintf(stderr, "Civic network test failed: %.*s\n", int(why.size()), why.data());
  std::exit(1);
}

int number(std::string_view text) {
  int result = -1;
  const auto end = text.data() + text.size();
  const auto parsed = std::from_chars(text.data(), end, result);
  check(parsed.ec == std::errc{} && parsed.ptr == end && result >= 0 && result <= 65535, "invalid number");
  return result;
}

void policy(Session &s, LeadershipOrder choice, int value, int serialOffset = 0) {
  Command cmd{Verb::Leadership, int(choice), value};
  cmd.serial = s.ledger()->leader.serial + serialOffset;
  s.command(cmd);
}

void request(Session &s, int serial, int resident = 0, bool cancel = false) {
  Command cmd{Verb::Errand, int(cancel), resident};
  cmd.serial = serial;
  s.command(cmd);
}

void privateBooks(const Session &s) {
  const auto &t = *s.ledger();
  const auto &w = *s.world;
  int reserved = t.errand.reserved(), meals = 0;
  for (const auto &r : t.adults) {
    check(w.valid(r.id) && w.objects[r.id].owner == s.local, "foreign resident in private books");
    if (r.agreement.publicWork()) {
      reserved += r.agreement.coins + r.agreement.premium;
      meals += r.agreement.meals;
    }
  }
  check(reserved == t.heldCoins && meals == t.heldMeals, "wage and bonus escrow");
  check(!t.leader.resident || t.find(t.leader.resident), "leader outside town");
  check(!t.errand.active() || t.find(t.errand.resident), "foreign errand assignment");
  if (s.authority())
    return;
  check(s.verified == unsigned(w.tick + 1), "lost a private snapshot");
  const auto &opponent = w.sides[0];
  check(!opponent.base && opponent.stock == Stock{} && opponent.collected == Stock{} && !opponent.ore,
        "opponent treasury or stores leaked");
  for (int id : w.actors) {
    const auto &u = w.objects[id];
    if (u.owner == 0)
      check(!u.load && !t.find(id) && w.sight[s.local].at(u.p) == 2, "foreign actor leaked");
  }
}

// No map fixtures or stock edits. Start the normal Plains founding project,
// then sample the real construction job and a full day of household income.
constexpr int day = Community::day;
int nextTick(int tick) {
  return std::min(day, tick + (tick < 10 * tickRate ? tickRate / 2 : 5 * tickRate));
}
std::string barrier(int tick) {
  return "Civic turn " + std::to_string(tick);
}
bool heard(const Session &s, int slot, std::string_view text) {
  return !s.chat.empty() && s.chat.back().slot == slot && s.chat.back().text == text;
}

struct Town {
  int leader = 0;
  void direct(Session &s) {
    const int tick = s.world->tick;
    const auto &t = *s.ledger();
    const auto &l = t.leader;
    const bool host = s.authority();
    const int tax = host ? 5 : 25;
    const auto goal = host ? TownGoal::Food : TownGoal::Housing;
    const auto style = host ? LeadershipStyle::Compel : LeadershipStyle::Reward;
    privateBooks(s);
    if (!tick) {
      check(t.adults.size() == 8 && !l.resident && !l.tax, "unexpected founding policy");
      leader = t.adults.front().id;
      policy(s, LeadershipOrder::Appoint, leader);
      return;
    }
    check(l.resident == leader, "appointment or foreign takeover");
    if (tick == tickRate / 2)
      policy(s, LeadershipOrder::Tax, tax);
    else if (tick == tickRate)
      policy(s, LeadershipOrder::Goal, int(goal));
    else if (tick == tickRate * 3 / 2)
      policy(s, LeadershipOrder::Style, int(style));
    else if (tick == 2 * tickRate) {
      if (host)
        policy(s, LeadershipOrder::Penalty, int(Penalty::Duty));
      else
        policy(s, LeadershipOrder::Bonus, 3);
    }
    // The guest entrusts the budget midway through the day. Earlier
    // work keeps its original rate. Neither the host nor the player can
    // see the other household's ledger.
    if (!host && tick == day / 2)
      policy(s, LeadershipOrder::Style, int(LeadershipStyle::Entrust));
    if (tick >= 5 * tickRate / 2) {
      const bool delegated = !host && tick > day / 2;
      check(l.serial == 5 + int(delegated) && l.tax == tax && l.goal == goal && l.current == goal &&
                l.style == (delegated ? LeadershipStyle::Entrust : style),
            "independent policy or stale directive accepted");
      check(host ? l.penalty == Penalty::Duty : l.reward == 3, "penalty or reward crossed seats");
      check(delegated ? l.budget.reserve >= 12 && l.rate() <= tax && l.budget.bonus <= 3
                      : l.budget == TownBudget{},
            "delegation did not stay within this town's limits");
    }
    if (tick == day) {
      int taxes = 0, fines = 0, premiums = 0, refused = 0;
      for (const auto &f : t.families) {
        taxes += f.civic.taxes;
        fines += f.civic.fines;
        premiums += f.civic.rewards;
        refused += f.civic.refusals;
      }
      check(taxes == l.taxes && fines == l.fines && premiums == l.bonuses && refused == l.refusals,
            "family balances differ from town records");
      int collected = 0;
      for (const auto &entry : t.history) {
        if (entry.reason != Entry::TreasuryTax)
          continue;
        check(entry.tick == day && entry.coins > 0 && entry.good == Resource::Gold &&
                  t.household(entry.family),
              "tax entry has no paying household");
        collected += entry.coins;
      }
      check(collected == l.taxes, "day-end receipts do not reconcile with the council");
    }
  }
};

struct Guest : Town {
  int rival = 0, serial = 0, worker = 0, family = 0, purse = 0, income = 0, reward = 0;
  bool paid = false;
  int bestHousing = 0;
  void inspect(Session &s) {
    const int tick = s.world->tick;
    const auto &t = *s.ledger();
    const auto &e = t.errand;
    direct(s);
    if (!tick) {
      check(!t.find(rival) && !s.world->valid(rival), "rival leader visible at founding");
      return;
    }
    if (tick == tickRate) {
      check(e.kind == ErrandKind::Build && e.stage == ErrandStage::Offered &&
                e.site == s.world->sides[s.local].base && s.world->valid(e.site),
            "missing real town-centre request");
      serial = e.serial;
      reward = e.reward;
      request(s, serial, rival);
      request(s, serial); // The host chooses the nearest eligible resident.
    }
    if (tick == tickRate * 3 / 2) {
      check(s.status == "Choose an available worker." && e.serial == serial && e.active() &&
                e.reserved() > 0,
            "foreign errand order or ordinary automatic assignment");
      worker = e.resident;
      const auto &r = *t.find(worker);
      const auto &f = t.families[r.family];
      family = f.id;
      purse = f.coins;
      income = r.earned;
      request(s, serial); // An active notice cannot be purchased twice.
    }
    if (tick == 2 * tickRate) {
      check(s.status == "That work is no longer available.", "replayed acceptance");
      request(s, serial - 1, worker, true);
    }
    if (tick == 5 * tickRate / 2) {
      check(s.status == "That request has changed." && e.active(), "stale cancellation");
      policy(s, LeadershipOrder::Tax, 40, -1);
    }
    if (tick == 3 * tickRate) {
      check(s.status == "The council has changed. Check the current order.", "stale tax order");
      policy(s, LeadershipOrder::Appoint, rival);
    }
    if (tick == 7 * tickRate / 2) {
      check(s.status == "Choose a different living resident from this town.", "rival appointment");
      policy(s, LeadershipOrder::Tax, 45);
    }
    if (tick == 4 * tickRate)
      check(s.status == "Set the rate in steps of five, up to 40 percent.", "illegal tax");
    if (t.leader.current == TownGoal::Housing)
      bestHousing = std::max(bestHousing, t.leader.progress);
    if (worker && !paid) {
      check(e.serial == serial && e.resident == worker && (e.active() || e.stage == ErrandStage::Paid),
            "work ended before payment");
      if (e.stage == ErrandStage::Paid) {
        const auto *home = t.household(family);
        const auto *r = t.find(worker);
        check(r && home && reward > 0 && e.progress == e.goal && !e.reserved() &&
                  r->earned >= income + reward && home->coins >= purse + reward &&
                  home->civic.levy >= 25 * reward,
              "earned family pay or taxable income missing");
        check(std::ranges::count_if(t.history,
                                    [&](const Statement &entry) {
                                      return entry.reason == Entry::BonusPaid && entry.resident == worker &&
                                             entry.family == family && entry.coins == reward;
                                    }) == 1,
              "one payment in the correct household ledger");
        paid = true;
      }
    }
    if (tick == day) {
      check(paid && t.leader.taxes > 0 && bestHousing > 0, "missing pay, tax or housing progress");
      check(t.leader.completed == 1 && t.leader.until == day * 2 && !t.leader.progress,
            "daily pledge did not roll over at the original deadline");
      std::printf("Guest leader %d, worker %d, family %d, reward %d, tax collected %d, %u private views.\n",
                  leader, worker, family, reward, t.leader.taxes, s.verified);
    }
  }
};
} // namespace

int main(int argc, char **argv) {
  const bool both = argc == 1;
  const std::string_view mode = both ? "" : argv[1];
  check(both || (argc == 3 && (mode == "host" || mode == "guest")),
        "usage: test_civic_network [host 0 | guest PORT]");
  const bool server = both || mode == "host", client = both || mode == "guest";
  Session h, g;
  if (server) {
    check(h.host(both ? 0 : number(argv[2]), true), "listen on loopback");
    h.settings.slots[1].seat = Seat::Open;
    std::printf("LISTENING %d\n", h.port());
    std::fflush(stdout);
  }
  if (client) {
    int port = both ? h.port() : number(argv[2]);
    check(port && g.join("127.0.0.1:" + std::to_string(port), "Neighbour", Faction::Rome), "connect");
  }
  Town host;
  Guest guest;
  int stop = 0, inspect = 0;
  bool ready = false, ack = false;
  // Chat here is just a loopback barrier. Commands are sent before the
  // marker on the same TCP connection. No timing assumption about which
  // process runs first, and no request for a host's private ledger.
  const auto deadline = std::chrono::steady_clock::now() + 45s;
  while (std::chrono::steady_clock::now() < deadline) {
    bool waiting = true;
    if (server) {
      const bool advance = h.world && h.world->tick < stop;
      h.update(advance && !h.crowded() ? 1. / tickRate : 0.);
      waiting = !advance;
      check(h.online(), "host disconnected");
      if (!h.world && h.settings.slots[1].seat == Seat::Human && h.settings.slots[1].ready) {
        check(h.start(), "begin match");
        check(h.ledger() && !h.ledger()->adults.empty(), "no founding residents");
        // Deliberately give this test guest an actual foreign ID to try.
        h.say(std::to_string(h.ledger()->adults.front().id));
      }
      if (h.world) {
        if (ack && !both && h.settings.slots[1].seat != Seat::Human)
          return 0;
        check(h.settings.slots[1].seat == Seat::Human && !h.world->finished(),
              "guest left before completion");
        if (!ack && h.world->tick == stop && heard(h, 1, barrier(stop))) {
          host.direct(h);
          if (stop == day) {
            std::printf("Host leader %d, tax %d%%, tick %d.\n", host.leader, h.ledger()->leader.tax, stop);
            h.say("Civic checks passed");
            ack = true;
          } else
            stop = nextTick(stop);
        }
      }
    }
    if (client) {
      g.update(0.);
      check(g.online(), g.status);
      if (!ready && g.mode == Mode::Guest) {
        check(g.local == 1 && g.settings.map == Map::Plains && g.settings.fog, "wrong town or map");
        auto seat = g.settings.slots[g.local];
        seat.ready = true;
        g.ready(seat);
        ready = true;
      }
      if (g.world && g.verified) {
        if (!guest.rival && !g.chat.empty() && g.chat.front().slot == 0)
          guest.rival = number(g.chat.front().text);
        if (guest.rival && g.world->tick == inspect) {
          guest.inspect(g);
          g.say(barrier(inspect));
          inspect = inspect == day ? -1 : nextTick(inspect);
        }
        if (inspect < 0 && heard(g, 0, "Civic checks passed"))
          return 0;
        if (!both && g.world->tick < inspect)
          waiting = false;
      }
    }
    if (waiting || (!both && server && h.world->tick % 10 == 0))
      std::this_thread::sleep_for(1ms);
    else if (!both && client)
      std::this_thread::yield();
  }
  std::fprintf(stderr, "Timed out at host target %d and guest checkpoint %d.\n", stop, inspect);
  return 1;
}
