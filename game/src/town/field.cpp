#include "community.hpp"
#include "siege.hpp"
#include <utility>

namespace battle::rts {
namespace {
bool professional(FieldRole role) {
  return role == FieldRole::Sword || role == FieldRole::Spear || role == FieldRole::Archer;
}
Kind trainedKind(FieldRole role) {
  return role == FieldRole::Archer ? Kind::Bowman : role == FieldRole::Spear ? Kind::Spear : Kind::Guard;
}
}

int Community::dischargeSite(const Object& u)const{
  int best=0;
  for(auto k:{Kind::Armoury,Kind::Barracks,Kind::Range,Kind::Town}){
    int id=w.nearest(u.owner,u.p,k);
    if(id&&(!best||(w.objects[id].p-u.p).sq()<(w.objects[best].p-u.p).sq()))best=id;
  }
  return best;
}
// The issue stays on the resident until the store receives it. The visit
// names one article for display and never holds a second copy of the equipment.
void Community::beginDischarge(Resident& r,Object& u,int site){
  Visit v;
  v.action=Allocation::Discharge;
  v.destination=site;
  v.quantity=1;
  for(auto g:militaryGoods)if(r.equipped.loan(g)){v.good=g;break;}
  r.directed=true;
  r.post={};
  w.issue(u,{});
  beginVisit(r,u,v);
}

// Route explicit battlefield orders through a single host transaction. Ordinary
// work assignments still honour escrow and wait for a courier's return.
std::string Community::fieldOrder(int player, const Command& c) {
  if (c.value >= int(FieldOrder::Count) || c.ids.empty() || c.rate || c.serial)
    return "Select your residents first.";
  const auto order = FieldOrder(c.value);
  const bool arm = order == FieldOrder::Arm;
  const bool release = order == FieldOrder::Release;
  const bool callUp = order == FieldOrder::Muster || order == FieldOrder::Advance ||
                      order == FieldOrder::Attack || order == FieldOrder::Patrol;
  auto& t = towns[player];
  if (arm) {
    if (c.target < int(FieldRole::Levy) || c.target >= int(FieldRole::Count))
      return "Choose a militia role.";
  } else if (order == FieldOrder::Attack) {
    if (!w.valid(c.target) || !w.objects[c.target].active() ||
        !w.visible(player, w.objects[c.target]) || !w.enemy(player, w.objects[c.target].owner))
      return "Select a visible enemy or advance into the fog.";
  } else if (c.target) {
    return "Unexpected field order target.";
  }
  Command dispatch{Verb::Hold, 0, 0, c.p, c.ids};
  auto& ids = dispatch.ids;
  std::ranges::sort(ids);
  if (std::ranges::adjacent_find(ids) != ids.end()) return "Duplicate resident.";
  std::vector<Resident*> group;
  std::vector<int> siege;
  std::vector<int> returns;
  returns.reserve(ids.size());
  group.reserve(ids.size());
  const auto role = arm ? FieldRole(c.target) : FieldRole::None;
  for (int id : ids) {
    auto it = std::ranges::lower_bound(t.adults, id, {}, &Resident::id);
    if (it == t.adults.end() || it->id != id || !w.valid(id) || w.objects[id].owner != player ||
        !mobile(w.objects[id].kind) || w.objects[id].controlled())
      return "Choose residents under your command.";
    if (professional(role) && !jobAllowed(role == FieldRole::Archer ? Job::Archer : Job::Watch, w.personSeed(id)))
      return "This group includes people who cannot train for that role.";
    const auto& u=w.objects[id];
    int station=siegePost(w,*it);
    if(station&&!release&&(arm||w.objects[station].kind!=Kind::Ram))
      return arm?"Release the siege crew before changing arms.":"Wait for the crew to finish assembly.";
    siege.push_back(station);
    const bool change=arm&&(!military(u.kind)||!professional(role)||trainedKind(role)!=u.kind);
    int site=0;
    if(!station&&it->equipped.borrowed&&(release||change)){
      site=dischargeSite(u);
      if(!site)return "No standing armoury, training yard or town hall can accept the loan.";
    }
    returns.push_back(site);
    group.push_back(&*it);
  }
  switch (order) {
  case FieldOrder::Move: dispatch.verb = Verb::Go; break;
  case FieldOrder::Recall: dispatch.verb = Verb::Go; dispatch.p = w.sides[player].capital; break;
  case FieldOrder::Advance: dispatch.verb = Verb::AttackMove; break;
  case FieldOrder::Attack: dispatch.verb = Verb::Target; dispatch.target = c.target; break;
  case FieldOrder::Patrol: dispatch.verb = Verb::Patrol; break;
  case FieldOrder::Halt: dispatch.verb = Verb::Stop; break;
  case FieldOrder::Muster:
    if (const auto& side = w.sides[player]; side.rallied) {
      dispatch.verb = Verb::Go;
      dispatch.p = side.rally;
    }
    break;
  default: break;
  }

  // A family resents being pressed out of its livelihood once. Redirecting
  // a column or correcting a destination never costs more trust.
  std::vector<int> penalty(t.families.size());
  ids.clear();
  for (size_t i=0;i<group.size();++i) {
    auto& r = *group[i];
    auto& u = w.objects[r.id];
    // A mixed formation contains one machine, even if all its occupants
    // are selected. Leave household gear and personal orders on the crew.
    if(int station=siege[i]){
      if(release){
        if(siegePost(w,r))releaseCrew(player,station);
      }else if(std::ranges::find(ids,station)==ids.end())ids.push_back(station);
      continue;
    }
    if(u.afloat){
      redirectBoat(r.id,c);
      continue;
    }
    if(release&&!r.directed&&r.fieldRole==FieldRole::None&&!military(u.kind)&&!r.equipped.borrowed)continue;
    if (!release && !r.directed && r.fieldRole == FieldRole::None && !military(u.kind)) {
      const bool busy = r.agreement.active() || r.visit.active() || r.fitting || u.inside || r.freeUntil > w.tick;
      int loss = busy ? 4 : callUp || arm ? 2 : 0;
      if (t.watch.alert(w.tick)) loss /= 2;
      penalty[r.family] = std::max(penalty[r.family], loss);
    }
    interruptDuty(t, r, u);
    if (release||arm) {
      r.fieldRole=role;
      r.equipping=(professional(role)&&u.kind!=trainedKind(role))||role==FieldRole::Club||role==FieldRole::Thrower;
      if(int site=returns[i]){
        if(release)r.choice=Job::Auto;
        beginDischarge(r,u,site);
        continue;
      }
    }
    if (release) {
      if (military(u.kind)||u.levy) demobilise(r, u);
      r.directed = u.levy = false;
      r.choice=Job::Auto;
      continue;
    }
    ids.push_back(r.id);
    if (arm) {
      if ((military(u.kind) && (!professional(role) || trainedKind(role) != u.kind)) ||
          (!military(u.kind)&&!r.equipped.pieces.empty())) demobilise(r, u);
    } else if (callUp && r.fieldRole == FieldRole::None) {
      r.fieldRole = military(u.kind) ? u.kind == Kind::Bowman ? FieldRole::Archer :
                    u.kind == Kind::Spear ? FieldRole::Spear : FieldRole::Sword : FieldRole::Levy;
    }
    u.levy = r.fieldRole != FieldRole::None && u.kind == Kind::Worker;
    if(u.levy&&!r.equipping&&!irregular(r.fieldRole))wearOwn(t,r,u,w.personSeed(r.id),w.tick);
    if(u.levy&&r.fieldRole==FieldRole::Scout){u.recon=true;u.travelBonus=12;}
    r.directed = true;
    r.manualUntil = w.tick + 3 * tickRate;
    if (military(u.kind)) r.post = {Duty::Field};
  }
  for (size_t i = 0; i < penalty.size(); ++i) {
    auto& trust = t.families[i].civic.trust;
    trust = std::max(0, trust - penalty[i]);
  }
  pollFamilies(t);
  if (ids.empty()) return {};
  return w.apply(player, dispatch);
}

void Community::fieldService(int player, TownView& t) {
  if (w.tick % (tickRate / 2)) return;
  for (auto& r : t.adults) {
    if (!r.directed) continue;
    auto& u = w.objects[r.id];
    if (u.controlled()||r.visit.active()||siegePost(w,r)) continue;
    if (r.agreement.active()) {
      auto& a=r.agreement;
      if(!w.valid(r.workplace)||a.due<=w.tick){
        cancel(r,u);
      }else if(!u.inside&&!u.enemy&&u.order.task!=Task::Garrison){
        w.issue(u,{Task::Garrison,r.workplace,w.objects[r.workplace].p});
      }
      continue;
    }
    if(u.levy&&r.fieldRole==FieldRole::Scout){u.recon=true;u.travelBonus=12;}
    if (r.fieldRole == FieldRole::None && u.order.task == Task::Idle && !u.enemy) {
      if (r.manualUntil <= w.tick + tickRate) {
        r.directed = false;
        r.post = {};
        r.manualUntil = 0;
      }
      continue;
    }
    r.manualUntil = w.tick + 3 * tickRate;
    if (military(u.kind)) {
      const bool fresh = std::exchange(r.equipping, false);
      r.post = {Duty::Field};
      if (u.order.task == Task::Idle && !u.enemy) w.issue(u, {Task::Guard, 0, u.p});
      if (fresh && !u.enemy) gatherAtFlag(u);
      continue;
    }
    if (!r.equipping || u.enemy) continue;
    if(irregular(r.fieldRole)){
      improvise(t,r,u);
      continue;
    }
    const bool bow = r.fieldRole == FieldRole::Archer;
    const Job job=bow?Job::Archer:Job::Watch;
    int yard = w.nearest(player, u.p, bow ? Kind::Range : Kind::Barracks);
    if (!yard)yard=w.nearest(player,u.p,Kind::Armoury);
    if(!yard)continue;
    if(!canTrain(t,r,job)){
      if(bow&&w.objects[yard].kind==Kind::Range&&w.sides[player].stock[1]>=bowTimber)
        accept(r,u,Job::Smith,yard);
      continue;
    }
    accept(r,u,job,yard);
  }
}
} // namespace battle::rts
