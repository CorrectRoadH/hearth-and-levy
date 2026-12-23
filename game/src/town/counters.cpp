#include "community.hpp"
#include "handwork.hpp"

namespace battle::rts {
using enum Kind;

bool Community::attended(const Resident &r, const Object &u, int site) const {
  if (!site || !w.valid(site) || towns[u.owner].control.resident != r.id || !u.controlled() ||
      !u.active() || u.stance != Stance::Ready || u.load || u.delay || r.agreement.active() ||
      r.visit.active())
    return false;
  const auto &pilot = controllers[u.owner];
  const auto &b = w.objects[site];
  return w.tick - pilot.received <= drive::stale && w.tick >= pilot.nextTransfer && !pilot.buttons &&
         !pilot.pressed && b.owner == u.owner && b.complete() &&
         interaction(w, u, pilot.yaw, pilot.pitch) == site;
}

CounterQuote Community::quote(const TownView &t, const Resident &r, const Object &u, int site) const {
  CounterQuote q;
  const auto &b = w.objects[site];
  if (b.owner != u.owner || !b.complete() || r.agreement.active() || u.load || r.visit.active())
    return q;
  if (b.kind == Town) {
    q.site = site;
    q.crop = kitchen(u.owner, t, q.timber);
    return q;
  }
  if (b.kind != Market)
    return q;
  q.site = site;
  const auto &m = t.market;
  if (u.kind != Worker || !m.open || (m.office.resident && m.office.resident != u.id))
    return q;
  const auto &side = w.sides[u.owner];
  const auto pay = t.shiftPay(r, Job::Trade, side.stock[3], side.stock[0]);
  if (!pay.funded())
    return q;
  const bool postOpen = w.nearest(-1, u.p, Kind::Post) != 0;
  const auto automatic = shipment(u.owner, t, r);
  const bool reservedMeal =
      !automatic.buy && automatic.good == Resource::Food && automatic.quantity > side.stock[0] - pay.meals;
  if (automatic.quantity && !reservedMeal && (postOpen || automatic.partner >= 0)) {
    q.freight = automatic.good;
    q.quantity = automatic.quantity;
    q.buy = automatic.buy;
  }
  // A direct load must not replace an existing request or spend the
  // freight carrier's wage. Each direction is a separate possible trip.
  if (!postOpen || m.request.quantity)
    return q;
  constexpr int cart = 8;
  for (auto g : goods) {
    auto &line = q.lines[int(g)];
    line.buyPrice = post.quote(g, true);
    line.sellPrice = post.quote(g, false);
    line.buy = std::min({cart, post.stock[g], (side.stock[3] - pay.coins) / line.buyPrice});
    const int supply = t.balance(side, g) - (g == Resource::Food ? pay.meals : 0);
    line.sell = std::min({cart, supply, post.stock[Resource::Gold] / line.sellPrice});
  }
  return q;
}
void Community::refreshCounter(int player) {
  auto &t = towns[player];
  t.counter = {};
  const int id = t.control.resident;
  if (!w.valid(id))
    return;
  auto &u = w.objects[id];
  if (!u.active() || u.load)
    return;
  const int site = interaction(w, u, u.angle, u.lookPitch);
  if (!site)
    return;
  if (auto *r = t.find(id))
    t.counter = quote(t, *r, u, site);
}

std::string Community::counter(int player, const Command &c) {
  auto &t = towns[player];
  if (c.value >= int(CounterAction::Count) || c.ids.size() != 3 || c.ids.front() != t.control.resident ||
      !w.valid(c.ids.front()) || !w.valid(c.ids.back()) || c.serial < 0 || c.rate < 0)
    return "Choose a resident at a counter.";
  auto &u = w.objects[c.ids.front()];
  auto *resident = t.find(u.id);
  if (u.owner != player || !u.controlled() || !resident)
    return "You no longer control this resident.";
  auto &r = *resident;
  auto &f = t.families[r.family];
  auto &b = w.objects[c.ids.back()];
  auto &pilot = controllers[player];
  const auto action = CounterAction(c.value);
  const bool empty = !c.target && !c.serial && !c.rate;
  // Leaving must always be possible even if the family has moved or a
  // delivery finishes while the player is taking shelter.
  if (action == CounterAction::Leave) {
    if (!empty || b.owner != player || u.inside != b.id)
      return "Choose your current shelter.";
    Point landing = u.landing;
    if (!w.nav.clear(landing) || distance(landing, b.p) > b.radius() + drive::doorReach + .5f)
      landing = residence(b.kind) ? w.streetLanding(b) : w.nearby(b.p, b.radius() + .94f, u.id);
    leave(u);
    if (w.nav.clear(landing))
      u.prev = u.p = u.landing = landing;
    u.doorway = 0;
    u.velocity = {};
    u.angle = u.lastAngle = pilot.yaw;
    pilot.nextTransfer = w.tick + 4;
    return {};
  }
  if (c.ids[1] != f.house)
    return "This resident has moved. Select their current home.";
  if (!attended(r, u, b.id) || t.committed(r))
    return "Stand still at the counter and face it.";
  auto &side = w.sides[player];
  auto result = Result::Exchanged;
  switch (action) {
  case CounterAction::Donate: {
    if (!store(b.kind) || c.target >= int(Resource::Hat) || !merchandise(Resource(c.target)) ||
        c.rate != 1 || c.serial)
      return "Choose one item to return to town stores.";
    const auto g = Resource(c.target);
    if (!r.possessions[g])
      return "That item is no longer in your bag.";
    --r.possessions[g];
    ++t.balance(side, g);
    t.log(w.tick, r, Entry::Donated, g, 1);
    prices(player, t, nextProject(player, t));
    break;
  }
  case CounterAction::Import:
  case CounterAction::Export: {
    if (b.kind != Market || c.target >= int(Resource::Hat) || !merchandise(Resource(c.target)) || !c.rate ||
        !c.serial)
      return "Choose a shipment at your market.";
    const bool buy = action == CounterAction::Import;
    const auto line = quote(t, r, u, b.id).lines[c.target];
    if (c.rate > (buy ? line.buy : line.sell) || c.serial != (buy ? line.buyPrice : line.sellPrice))
      return "The freight quote has changed. Check the desk again.";
    auto error = marketOrder(player, {buy ? Verb::Buy : Verb::Sell, c.target, c.rate, {}, {b.id}});
    if (!error.empty())
      return error;
    if (!shipment(player, t, r).quantity || !accept(r, u, Job::Trade, b.id) || !launchCart(r, u, b.id)) {
      t.market.request = {};
      return "That shipment is no longer available.";
    }
    result = Result::Dispatched;
    break;
  }
  case CounterAction::Commission:
  case CounterAction::ClearCommission: {
    if (b.kind != Tailor || r.fitting || c.rate)
      return "Finish the current fitting before changing the order.";
    if (action == CounterAction::ClearCommission) {
      if (!empty || !r.preferenceOrder.active())
        return "No clothing order is waiting.";
      r.want = r.preferenceOrder = {};
      r.commissionLimit = 0;
      break;
    }
    const auto fit = people::bodyFor(w.personSeed(r.id));
    if (c.target >= people::garmentCount || !c.style.valid() || !c.style.fits(fit))
      return "Choose a fitting cut.";
    const Request request{people::Slot(c.target), c.style};
    if (!w.valid(f.house) || !t.chest(f.house))
      return "A home wardrobe is needed for delivery.";
    if (f.spare(request.slot, fit).serial)
      return "That wardrobe slot is full.";
    if (!t.market.open)
      return "Open a market for clothing orders.";
    if (c.serial != priceOf(t, request))
      return "The tailor's quote has changed.";
    r.want = r.preferenceOrder = request;
    r.commissionLimit = c.serial;
    result = Result::Completed;
    break;
  }
  case CounterAction::Rest: {
    const bool home = residence(b.kind) && b.id == f.house;
    const int places = home ? householdSize(b.kind) : garrisonLimit(b.kind);
    if (!empty || !places)
      return "Choose your home or a town shelter.";
    if (int(b.sheltered.size()) >= places)
      return "All shelter places are taken.";
    w.issue(u, {});
    u.prev = u.landing = u.p;
    u.velocity = {};
    u.inside = b.id;
    b.sheltered.push_back(u.id);
    const Point outward = u.p - b.p;
    pilot.yaw = u.angle = u.lastAngle = steady::atan2(outward.x, outward.z);
    pilot.pitch = u.lookPitch = 0;
    pilot.nextTransfer = w.tick + 4;
    return {};
  }
  case CounterAction::StandDown: {
    if (!empty || !military(u.kind) || (b.kind != Range && b.kind != Barracks && b.kind != Town))
      return "Stand down at the hall or a training yard.";
    demobilise(r, u);
    r.choice = Job::Auto;
    r.fieldRole=FieldRole::None;
    r.directed=r.equipping=false;
    u.pose(Stance::Ready, w.tick);
    result = Result::Completed;
    break;
  }
  default:
    return "Unknown counter action.";
  }
  pilot.nextTransfer = w.tick + 4;
  feedback(u, result);
  return {};
}
} // namespace battle::rts
