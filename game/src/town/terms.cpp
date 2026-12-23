#include "community.hpp"

namespace battle::rts {
// A settlement covers one demand only. The defender puts public goods
// aside, then the petitioning town sends up to two soldiers to collect
// them from the very store its scout reported. No transfer by message.
std::string Community::settleTerms(int defender, int attacker, int tick) {
  if (attacker < 0 || attacker >= players || !w.enemy(defender, attacker))
    return "Choose a town that declared war on us.";
  auto &host = towns[defender];
  const auto notice = host.war.incoming[attacker];
  auto &claimant = towns[attacker];
  auto &c = claimant.war;
  if (!tick || notice.tick != tick || !notice.secondsLeft(w.tick) || !c.declared() || c.rival != defender ||
      notice.good != c.reason || notice.quantity < 1 || notice.quantity > WarCouncil::termsLimit)
    return "Those terms have expired.";
  auto &stock = host.balance(w.sides[defender], notice.good);
  if (stock < notice.quantity)
    return "Not enough in town stores for these terms.";
  const int required = (notice.quantity + WarCouncil::carryLimit - 1) / WarCouncil::carryLimit;
  std::vector<int> envoys;
  for (auto &r : claimant.adults) {
    auto &u = w.objects[r.id];
    if (r.post.duty == Duty::Expedition && u.active() && !u.controlled() && !r.unpaidSince)
      envoys.push_back(r.id);
    if (int(envoys.size()) == required)
      break;
  }
  if (int(envoys.size()) != required)
    return "The other town has withdrawn its demand.";

  stock -= notice.quantity;
  host.war.demand[warIndex(notice.good)].available = stock;
  host.record(w.tick, Entry::PeaceTerms, notice.good, notice.quantity);
  host.war.incoming[attacker] = {};
  c.stage = WarStage::Collect;
  c.approved = false;
  c.pledged = notice.quantity;
  c.since = w.tick;
  c.until = w.tick + day;
  const int until = w.tick + 2 * day;
  reports[attacker].truceUntil[defender] = reports[defender].truceUntil[attacker] = until;
  host.war.treaties[attacker] = {notice.good, notice.quantity, until};
  auto &side = w.sides[attacker];
  for (auto &r : claimant.adults) {
    if (r.post.duty != Duty::Expedition)
      continue;
    auto &u = w.objects[r.id];
    if (std::ranges::find(envoys, r.id) != envoys.end())
      w.issue(u, {Task::Move, 0, c.objective, true});
    else {
      clearPost(claimant, r);
      // Allow the demobilised soldiers to return to patrol individually.
      r.post = {Duty::Respond, side.base, w.tick + day / 2};
      w.issue(u, {Task::Move, 0, side.capital});
    }
    u.order.passage = int8_t(defender);
  }
  listings();
  std::string message = "Terms agreed for " + std::to_string(notice.quantity) + " " +
                        std::string(name(notice.good)) + ". Envoys will collect it.";
  w.notify(attacker, message, c.objective);
  w.notify(defender, message, c.objective);
  return {};
}

namespace {
// Count only the defenders this town can actually field. A declaration
// discloses neither the size of the expedition nor the rival's payroll.
bool thinWatch(const World &w, int player, const TownView &t) {
  if (std::ranges::count_if(t.war.incoming, [](const auto &n) { return n.tick != 0; }) > 1)
    return true;
  int home = 0;
  for (const auto &r : t.adults) {
    const auto &u = w.objects[r.id];
    if (military(u.kind) && u.active() && u.hp * 2 >= u.maxHp && !r.unpaidSince &&
        r.post.duty != Duty::Expedition && w.nearTown(player, u.p))
      ++home;
  }
  auto watch = t.watchReport(w, player);
  return home < t.watch.hostiles || 5 * home < 4 * (watch.guards.target + watch.archers.target);
}
} // namespace

void Community::considerTerms(int player) {
  auto &t = towns[player];
  const auto &side = w.sides[player];
  int mouths = int(t.adults.size());
  for (const auto &f : t.families)
    mouths += int(f.children.size());
  for (int other = 0; other < players; ++other) {
    auto n = t.war.incoming[other];
    // Give the player time to recall their army. An independent town can
    // offer genuine excess but never its seed, wages or household needs.
    const int subject = warIndex(n.good);
    if (subject < 0 || n.storm() || !n.secondsLeft(w.tick) || w.tick - n.tick < 4 * tickRate)
      continue;
    auto &d = t.war.demand[subject];
    if (d.pressure || d.support)
      continue;
    // A short-handed watch can trade a future stockpile for a truce.
    // Never spend the next project's costs, fuel, meals or weapon orders.
    const auto &m = t.market;
    const bool pressed = n.good != Resource::Food && thinWatch(w, player, t);
    if (m.wanted[n.good] && !pressed)
      continue;
    int keep = std::max(d.required, m.household[n.good]);
    const int stock = t.balance(side, n.good);
    const int goal = m.goal[n.good];
    if (!pressed || n.good != Resource::Wood || goal != MarketBook{}.goal[n.good])
      keep = std::max(keep, goal);
    else if (stock < goal + n.quantity && stock + d.arriving >= goal + n.quantity &&
             n.secondsLeft(w.tick) > 4)
      // Give an expected timber delivery time to land before dipping into
      // the normal buffer. Pay only from the stores already in hand.
      continue;
    if (n.good == Resource::Food)
      keep = std::max(keep, 2 * mouths);
    if (n.good == Resource::Wood) {
      keep = std::max(keep, spec(Kind::Farm).cost[1]);
      if (side.stock[0] < mouths)
        keep += (mouths + 6) / 7;
    }
    if (!m.request.buy && m.request.good == n.good)
      keep += m.request.quantity;
    if (stock < keep + n.quantity)
      continue;
    settleTerms(player, other, n.tick);
  }
}

void Community::releaseTerms(int player) {
  auto &c = towns[player].war;
  if (!c.pledged)
    return;
  auto &defender = towns[c.rival];
  auto &stock = defender.balance(w.sides[c.rival], c.reason);
  stock += c.pledged;
  defender.war.demand[warIndex(c.reason)].available = stock;
  defender.war.treaties[player].handover = Handover::Refunded;
  defender.record(w.tick, Entry::TermsRefund, c.reason, c.pledged);
  w.notify(c.rival, "Collection failed. The goods are back in town stores.", c.objective);
  c.pledged = 0;
}

void Community::collectTerms(int player, const std::vector<int> &party) {
  auto &t = towns[player];
  auto &c = t.war;
  if (w.tick >= c.until || int(party.size()) * WarCouncil::carryLimit < c.pledged) {
    recall(player, w.tick >= c.until ? WarOutcome::Timeout : WarOutcome::Losses);
    return;
  }
  if (w.sight[player].at(c.objective) != 2)
    return;
  const Object *site = observedStore(c);
  if (!site) {
    recall(player, WarOutcome::Empty);
    return;
  }
  bool together = true;
  for (int id : party) {
    auto &u = w.objects[id];
    if (atStore(u, *site))
      continue;
    together = false;
    if (u.order.target != site->id) {
      w.issue(u, {Task::Move, site->id, site->p, true});
      u.order.passage = int8_t(c.rival);
    }
  }
  if (!together)
    return;
  // From here on, any losses are real cargo losses. The defender's
  // reservation has been handed over and cannot be refunded.
  for (int id : party) {
    auto &posting = t.find(id)->post;
    posting.spoils = std::min(c.pledged, WarCouncil::carryLimit);
    c.pledged -= posting.spoils;
  }
  towns[c.rival].war.treaties[player].handover = Handover::Collected;
  w.notify(c.rival, "The envoys have collected the agreed supplies.", site->p);
  recall(player, WarOutcome::Treaty);
}
} // namespace battle::rts
