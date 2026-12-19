#include "community.hpp"

namespace battle::rts {
// Called after validating the entire selection. A field order takes effect
// now, so nobody keeps a second, hidden order to finish a delivery later.
void Community::interruptDuty(TownView& t, Resident& r, Object& u) {
  const int player = u.owner;
  if(r.trip.active()){r.trip={};r.lastOuting=w.tick;}
  auto& side = w.sides[player];

  // A cart can itself be the subject of another resident's paid escort.
  const auto& errand = t.errand;
  if ((errand.active() && errand.resident == r.id) ||
      (errand.kind == ErrandKind::Escort && errand.site == r.id))
    finishErrand(player, false);
  if (t.market.office.resident == r.id)
    t.market.office.resident = 0;

  // The courier's displayed load may be a projection of a reserved visit,
  // or a separate shift with the visit queued behind it. Refund the visit
  // first so a projected load is never also salvaged below.
  if (r.visit.active())
    finishVisit(r, u, false);

  // The maker, not the wearer, holds the materials, price and ticket.
  // When both are selected, the first cancellation closes both ends.
  if (r.fitting && r.fitting != r.agreement.ticket) {
    for (auto& maker : t.adults)
      if (maker.agreement.ticket == r.fitting && maker.agreement.craft.wearer == r.id) {
        settle(maker, w.objects[maker.id], false);
        break;
      }
  }

  const auto& a = r.agreement;
  if (a.active()) {
    // A cancelled outbound cart releases both parties' escrow. Returning
    // empty-handed from an aborted exchange already unlocked the seller.
    unlock(a);
    if (u.load) {
      const auto good = u.cargo;
      const int n = u.load;
      if (a.personal() || a.pact == Pact::Household) {
        // Ownership passes to a private customer only on delivery.
        r.possessions[good] += n;
        t.log(w.tick, r, Entry::Gathered, good, n);
      } else if (r.job == Job::Trade && !a.progress) {
        t.balance(side, good) += n;
        t.log(w.tick, r, Entry::Refunded, good, n);
      } else {
        // Only physical hand-off can put a cut load or the proceeds of a
        // completed exchange into public stock. A distant order drops it.
        const auto reached = [&](int id) {
          if (!id) return false;
          const auto& b = w.objects[id];
          return u.inside ? u.inside == id : (u.p - b.p).sq() < sq(b.radius() + drive::storeReach);
        };
        const bool saved = reached(w.nearestStore(player, u.p)) ||
                           (r.job == Job::Trade && reached(w.nearest(player, u.p, Kind::Market)));
        if (saved)
          t.balance(side, good) += n;
        t.log(w.tick, r, saved ? Entry::Salvaged : Entry::Lost, good, n);
      }
      u.load = 0;
    }
    // Reuse the normal cancellation ledger, including partial construction
    // credit, reserved equipment, craft inputs, field/sheep locks and leadership pay.
    settle(r, u, false);
  }

  if (r.post.duty == Duty::Expedition) {
    auto& war = t.war;
    if (int n = r.post.spoils) {
      const int store = w.nearestStore(player, u.p);
      const bool saved = store && atStore(u, w.objects[store]);
      if (saved) {
        t.balance(side, war.reason) += n;
        war.delivered += n;
      }
      t.log(w.tick, r, saved ? Entry::Recovered : Entry::Lost, war.reason, n);
    }
    clearPost(t, r);
    if (war.stage == WarStage::Return) {
      if (!war.away) bringHome(player);
    } else if (!war.away || (war.stage == WarStage::Collect && war.away * WarCouncil::carryLimit < war.pledged)) {
      // Uncollected terms still belong to the defender.
      recall(player, WarOutcome::Recalled);
    }
  } else {
    clearPost(t, r);
  }

  leave(u);
  if (!military(u.kind)) {
    r.job = r.choice = Job::Auto;
    r.since = w.tick;
  }
  r.equipping = false;
  r.freeUntil = r.manualUntil = r.workplace = 0;
  r.preference = Job::Auto;
  r.deliverySince = -1;
  u.home = u.travelBonus = 0;
  u.recon = false;
  u.tradePartner = -1;
  w.issue(u, {});
}
} // namespace battle::rts
