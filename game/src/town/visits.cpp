#include "community.hpp"
#include <stdexcept>

namespace battle::rts {
void Community::beginVisit(Resident &r, Object &u, Visit v) {
  auto &t = towns[u.owner];
  if(v.action==Allocation::Sell||v.action==Allocation::Neighbour)
    v.levy=t.market.office.tax(v.good,v.payment);
  v.house = t.families[r.family].house;
  v.due = w.tick + day;
  r.visit = v;
  r.manualUntil = 0;
  if (!r.agreement.active())
    visit(r, u);
}
// Pending goods, garments and money are held in the resident's visit,
// outside of spendable stock. No extra cargo or sale is created on retry.
void Community::visit(Resident &r, Object &u) {
  auto &v = r.visit;
  if (!v.active())
    return;
  auto &f = towns[u.owner].families[r.family];
  if(v.action==Allocation::Discharge&&u.alive()){
    // Moving house does not cancel a loan. A razed yard redirects the
    // same loan to a surviving store, without restarting the deadline.
    v.house=f.house;
    if(!w.valid(v.destination)){v.destination=dischargeSite(u);v.insideSince=-1;}
  }
  if (!u.alive() || v.house != f.house || !w.valid(v.destination) ||
      w.objects[v.destination].owner != u.owner || v.due <= w.tick) {
    finishVisit(r, u, false);
    return;
  }
  auto *buyer = v.buyer ? towns[u.owner].household(v.buyer) : nullptr;
  if (v.buyer && (!buyer || !w.valid(buyer->house))) {
    finishVisit(r, u, false);
    return;
  }
  if (r.agreement.active() || u.enemy || r.post.duty==Duty::Shelter)
    return;
  // The physical load projects the reservation. Never credit it a second
  // time through the harvest/deposit path.
  if (v.carrying()) {
    u.cargo = v.good;
    u.load = v.quantity;
  }
  if (u.inside != v.destination) {
    v.insideSince = -1;
    if (u.inside)
      leave(u);
    if (u.order.task != Task::Garrison || u.order.target != v.destination)
      w.issue(u, {Task::Garrison, v.destination, w.objects[v.destination].p});
    return;
  }
  if (v.insideSince < 0)
    v.insideSince = w.tick;
  int duration = v.changing() ? 2 * tickRate : tickRate + std::min(tickRate, v.quantity * 2);
  if (w.tick - v.insideSince < duration)
    return;
  bool roundTrip = v.action == Allocation::BuyHome || v.action == Allocation::ProvisionHome || v.action == Allocation::Restock || buyer;
  int home = buyer ? buyer->house : v.house;
  if (roundTrip && home && !v.returning) {
    leave(u);
    v.destination = home;
    v.insideSince = -1;
    v.returning = true;
    u.cargo = v.good;
    u.load = v.quantity;
    w.issue(u, {Task::Garrison, home, w.objects[home].p});
    return;
  }
  finishVisit(r, u, true);
}
void Community::finishVisit(Resident &r, Object &u, bool success) {
  auto &t = towns[u.owner];
  auto &side = w.sides[u.owner];
  auto &f = t.families[r.family];
  auto v = r.visit;
  if (!v.active())
    return;
  if (!r.agreement.active() && v.carrying())
    u.load = 0;
  r.visit = {};
  auto *h = t.chest(v.house);
  if (!w.valid(v.house) || !h || h->family != f.id)
    h = nullptr;
  if (v.reservesRoom() && !h)
    success = false;
  if(v.action==Allocation::Borrow||v.action==Allocation::Repay){
    settleLoan(t,r,u,v,success,w.tick);
  }else if(v.action==Allocation::Discharge){
    if(success){
      demobilise(r,u);
      if(r.fieldRole==FieldRole::None){
        r.directed=r.equipping=false;r.manualUntil=0;
        if(r.freeUntil)r.freeUntil=w.tick+day/4;
      }else{
        u.levy=true;
        if(!r.equipping&&!irregular(r.fieldRole))wearOwn(t,r,u,w.personSeed(r.id),w.tick);
      }
    }else if(u.alive()){
      // An interrupted hand-in leaves ownership and current arms intact.
      r.equipping=false;
      r.freeUntil=0;
      r.choice=r.preference=Job::Auto;
      r.fieldRole=u.levy?FieldRole::Levy:FieldRole::None;
      r.directed=u.levy;
    }
  }else if (v.changing()) {
    if (success && v.garment.style.fits(people::bodyFor(w.personSeed(r.id)))) {
      auto &worn = r.clothes[int(v.slot)];
      f.store(v.slot, worn);
      worn = v.garment;
      u.outfit[v.slot] = worn.style;
      t.log(w.tick, r, Entry::Swapped, garment(v.slot), 1);
    } else
      f.store(v.slot, v.garment);
  } else {
    if (success && !v.automatic)
      r.tradeAfter = w.tick + day / 4;
    int n = v.quantity;
    auto g = v.good;
    int &owned = r.possessions[g];
    int &stock = t.balance(side, g);
    using enum Allocation;
    switch (v.action) {
    case Restock: {
      const auto *buyer = v.buyer ? t.household(v.buyer) : &f;
      if (!buyer)
        throw std::logic_error("Missing household for a market delivery");
      auto &recipient = t.families[buyer - t.families.data()];
      if (success) {
        (g == Resource::Food ? recipient.pantry : recipient.firewood) += n;
        if (v.buyer) {
          // The delivery fee is part of the money put aside by the buyer.
          --v.payment;
          t.pay(r, 1);
          t.log(w.tick, r, Entry::Wages, g, n, 1, v.buyer);
        }
        side.stock[3] += v.payment;
      } else {
        stock += n;
        recipient.coins += v.payment;
      }
      break;
    }
    case Neighbour: {
      auto it = std::ranges::lower_bound(t.families, v.buyer, {}, &Family::id);
      if (it == t.families.end() || it->id != v.buyer)
        throw std::logic_error("Missing household for a private sale");
      if (success) {
        (g == Resource::Food ? it->pantry : it->firewood) += n;
        f.coins += v.payment-v.levy;
      } else {
        owned += n;
        it->coins += v.payment;
      }
      break;
    }
    case Grant:
    case Buy:
      if (success) {
        owned += n;
        side.stock[3] += v.payment;
      } else {
        stock += n;
        (v.individual?r.pocket:f.coins) += v.payment;
      }
      break;
    case BuyHome:
      if(success){
        h->stock[g]+=n;
        side.stock[3]+=v.payment;
      }else{
        stock+=n;
        f.coins+=v.payment;
      }
      break;
    case ProvisionHome:
      if (success)
        h->stock[g] += n;
      else
        stock += n;
      break;
    case Deposit:
      if (success)
        h->stock[g] += n;
      else
        owned += n;
      break;
    case Withdraw:
    case StockPantry:
      if (!success) {
        if (h)
          h->stock[g] += n;
        else
          f.inheritance[g] += n;
      } else if (v.action == StockPantry)
        (g == Resource::Food ? f.pantry : f.firewood) += n;
      else
        owned += n;
      break;
    case Sell:
      if (success) {
        stock += n;
        f.coins += v.payment-v.levy;
      } else {
        owned += n;
        side.stock[3] += v.payment;
      }
      break;
    default:
      break;
    }
    if(success&&v.levy){
      side.stock[3]+=v.levy;
      t.market.office.collected+=v.levy;
      t.log(w.tick,r,Entry::MarketTax,g,0,v.levy);
    }
    Entry reason = v.action == Restock     ? (v.payment ? Entry::Sold : Entry::Rations)
                   : v.action == Neighbour ? Entry::Barter
                   : v.action == Sell      ? Entry::Purchased
                   : (v.action == Buy || v.action==BuyHome) ? Entry::Sold
                   : v.action == Deposit   ? Entry::StoredAtHome
                   : v.action == Withdraw || v.action == StockPantry ? Entry::WithdrawnAtHome
                                                                     : Entry::Allocated;
    t.log(w.tick, r, success ? reason : Entry::Refunded, g, n, v.payment, v.buyer);
  }
  if (!u.alive() || u.controlled() || r.agreement.active())
    return;
  bool stay = u.inside == f.house && f.house && r.freeUntil <= w.tick &&
              (hour(w.tick) >= 21 || hour(w.tick) < 6) && !military(u.kind);
  if (!stay) {
    leave(u);
    w.issue(u, {});
  }
}
} // namespace battle::rts
