#include "council.hpp"
#include "rts/homes.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
int timeLeft(const Errand &e, int tick) {
  return std::max(0, (e.until - tick + tickRate - 1) / tickRate);
}
std::string coins(int amount) {
  return format("{} coin{}", amount, amount == 1 ? "" : "s");
}
} // namespace

// The client follows the route assigned by the host. In particular, once
// a worker starts to carry supplies back, the source may no longer exist.
std::optional<Point> Council::errandTarget() const {
  const auto &e = town().errand;
  const auto &w = world();
  if (!e.active() && e.stage != ErrandStage::Offered)
    return {};
  if (e.active() && e.kind == ErrandKind::Supply && w.valid(e.resident)) {
    const auto &u = w.objects[e.resident];
    if (u.order.task == Task::Deposit) {
      if (w.valid(u.order.target)) {
        const auto &b = w.objects[u.order.target];
        if (residence(b.kind))
          return homeDoor(b, w.config.slots[session.local].faction);
        return b.p;
      }
      return u.controlled() ? u.order.p : side().capital;
    }
    if (u.load && !e.site)
      return side().capital;
  }
  if (!w.valid(e.site))
    return {};
  const auto &o = w.objects[e.site];
  if (o.owner != session.local && w.sight[session.local].at(o.p) != 2)
    return {};
  return o.p;
}

std::string Council::errandTitle() const {
  const auto &e = town().errand;
  const auto goal = e.active() ? format("{} / {}", e.progress, e.goal) : std::to_string(e.goal);
  switch (e.kind) {
  case ErrandKind::Supply:
    return format("Deliver {} {}", goal, name(e.good));
  case ErrandKind::Build:
  case ErrandKind::Repair: {
    const auto buildingName = world().valid(e.site) ? objectName(world().objects[e.site].kind) : "site";
    const auto progress =
        e.active() ? format("   {}%", std::min(100, 100 * e.progress / std::max(1, e.goal))) : "";
    return format("{} {}{}", e.kind == ErrandKind::Repair ? "Repair" : "Build", buildingName, progress);
  }
  case ErrandKind::Escort:
    return format("Escort cart   {} s", goal);
  default:
    return "No current request";
  }
}

std::string Council::errandHint() const {
  const auto &e = town().errand;
  switch (e.kind) {
  case ErrandKind::Supply:
    return "Gather for town stores. Only delivered goods count.";
  case ErrandKind::Build:
    return "Help the builders finish this project.";
  case ErrandKind::Repair:
    return "Restore this damaged building.";
  case ErrandKind::Escort:
    return "Keep within 9 m of the cart and stay for the delivery.";
  default:
    return {};
  }
}

void Council::locateErrand(int serial) {
  if (!playing() || town().errand.serial != serial)
    return;
  if (auto p = errandTarget()) {
    follow = false;
    centre(*p);
  }
}

void Council::errandOrder(int serial, int resident, bool cancel) {
  if (!playing() || world().finished() || side().defeated >= 0)
    return;
  const auto &e = town().errand;
  if (serial != e.serial || (cancel ? !e.active() : e.stage != ErrandStage::Offered))
    return;
  Command order{Verb::Errand, int(cancel), resident};
  order.serial = serial;
  command(order);
}

void Council::errandKey() {
  const auto &e = town().errand;
  if (viewControl.active()) {
    const auto *r = town().find(screen.subject);
    if (e.stage == ErrandStage::Offered && r && Community::errandEligible(*r, world().objects[r->id], e))
      errandOrder(e.serial, r->id);
    return;
  }
  if (e.active())
    locateErrand(e.serial);
  else if (e.stage == ErrandStage::Offered)
    errandOrder(e.serial, 0);
  else
    setPage(Page::Town);
}

void Council::errandCard() {
  const auto &e = town().errand;
  const bool offered = e.stage == ErrandStage::Offered;
  const bool paid = e.stage == ErrandStage::Paid;
  const Box card{42, 606, 349, 78};
  g.rect(card, 0x1c3033, .87f);
  g.rect({42, 606, 2, 78}, e.active() || paid ? green : brass);
  if (e.stage == ErrandStage::None) {
    g.mark(Mark::Flag, {67, 645}, 27, brass);
    g.text(92, 634, "Town errands", cream, Font::Bold);
    g.text(92, 657, "Requests appear when help is needed.", muted, Font::Tiny);
    return;
  }
  const auto *worker = town().find(e.resident);
  const auto who = worker ? residentName(worker->id) : std::string("Resident");
  const auto pay = coins(e.reward);
  const auto serial = e.serial;
  const bool openRequest = offered || e.active();
  const bool canInspect = worker && world().valid(e.resident);
  const auto tint = e.active() || paid ? green : gold;
  g.label(53, 622,
          offered      ? "TOWN ERRAND"
          : e.active() ? "IN PROGRESS"
          : paid       ? "ERRAND PAID"
                       : "ERRAND ENDED",
          tint);
  if (openRequest)
    g.text(268, 622, format("{} s", timeLeft(e, world().tick)), muted, Font::Tiny, Aln::Right);
  const float width = openRequest || canInspect ? 215.f : 325.f;
  g.text(53, 645, fit(errandTitle(), width), cream, Font::Bold);
  const auto detail = offered      ? format("{} for the household", pay)
                      : e.active() ? format("{}    /    {} reserved", who, coins(e.reserved()))
                      : paid       ? format("{} paid to {}'s family", pay, who)
                                   : "No bonus paid";
  g.text(53, 668, fit(detail, width, Font::Tiny), muted, Font::Tiny);
  if (canInspect)
    hit(
        {42, 606, 232, 78},
        [this, id = e.resident] {
          if (town().find(id) && world().valid(id)) {
            pick(id);
            follow = true;
            centre(world().objects[id].p);
          }
        },
        format("Follow {}. Press [V] to step in. {}", who, errandHint()));
  else if (offered)
    hit({42, 606, 232, 78}, [this, serial] { locateErrand(serial); }, errandHint());
  if (!openRequest) {
    if (canInspect)
      button({279, 627, 103, 35}, "Household",
             [this, id = town().families[worker->family].id] { openFamily(id); });
    return;
  }
  const bool enabled = !world().finished() && side().defeated < 0 && timeLeft(e, world().tick) > 0;
  const bool known = errandTarget().has_value();
  if (offered) {
    const bool funded = side().stock[3] >= e.reward;
    button(
        {279, 613, 103, 30}, "Assign   [J]", [this, serial] { errandOrder(serial, 0); }, false,
        funded ? format("Assign an available {} and reserve {}. {}",
                        e.kind == ErrandKind::Escort ? "soldier" : "worker", pay, errandHint())
               : "The treasury cannot cover this bonus.",
        enabled && funded);
    button(
        {279, 649, 103, 28}, "Locate", [this, serial] { locateErrand(serial); }, false,
        "Locate the work site. In first person, press [J] to volunteer.", known);
  } else {
    button(
        {279, 613, 103, 30}, "Locate   [J]", [this, serial] { locateErrand(serial); }, false, errandHint(),
        known);
    button(
        {279, 649, 103, 28}, "Cancel", [this, serial, id = e.resident] { errandOrder(serial, id, true); },
        false, "End the errand and release its bonus back to the treasury.", enabled);
  }
}

void Council::errandHud(const Resident &r, const Object &u) {
  const auto &e = town().errand;
  const bool offered = e.stage == ErrandStage::Offered;
  if (e.stage == ErrandStage::None || (offered ? !Community::errandEligible(r, u, e) : e.resident != u.id))
    return;
  const bool paid = e.stage == ErrandStage::Paid;
  const auto tint = paid || e.active() ? green : gold;
  const auto subtitle = offered && side().stock[3] < e.reward ? std::string("Waiting for treasury funds")
                        : offered     ? format("[J]   Volunteer    /    {} for your family", coins(e.reward))
                        : paid        ? format("{} paid to your family", coins(e.reward))
                        : !e.active() ? std::string("No bonus paid")
                        : e.kind == ErrandKind::Escort ? std::string("Stay within 9 m through delivery")
                        : u.order.task == Task::Deposit
                            ? std::string("Follow the marker. Press [E] to deliver.")
                        : e.kind == ErrandKind::Supply ? std::string("Hold [E] to gather for the town")
                                                       : std::string("Hold [E] at the marked site");
  const auto labelText = offered      ? "TOWN ERRAND"
                         : e.active() ? "YOUR ERRAND"
                         : paid       ? "ERRAND PAID"
                                      : "ERRAND ENDED";
  const float offset=heroMode()?57.f:0.f;
  g.fade({12, 12+offset, 398, 94}, 0x071217, .68f);
  g.rect({23, 24+offset, 2, 67}, tint, .86f);
  g.label(36, 32+offset, labelText, tint);
  if (offered || e.active())
    g.text(319, 32+offset, format("{} s", timeLeft(e, world().tick)), cream, Font::Tiny, Aln::Right);
  g.text(36, 56+offset, fit(errandTitle(), 310), cream, Font::Bold);
  g.text(36, 80+offset, spelt(subtitle), cream, Font::Tiny);
}
} // namespace battle::rts
