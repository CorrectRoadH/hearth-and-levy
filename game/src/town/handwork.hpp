#pragma once
#include "ledger.hpp"

namespace battle::rts {
// Counter requests carry the exact resident, household and station viewed
// by the player. Recheck all three and the quoted price on arrival.
inline Command counterOrder(const TownView &t, const Resident &r, int site, CounterAction action,
                            int target = 0, int quantity = 0, int price = 0, people::Style style = {}) {
  return {Verb::Counter, int(action), target, {},   {r.id, t.families[r.family].house, site},
          false,         quantity,    style,  price};
}

// The same site and task drive the prompt, host contract and visible stance.
// A healthy structure is a workplace or a point of interaction, never a
// default food source.
inline Job jobAt(const Object &site, int animal) {
  using enum Kind;
  if (building(site.kind) && (!site.complete() || site.hp < site.maxHp))
    return Job::Build;
  switch (site.kind) {
  case Town:
    return Job::Cook;
  case Market:
    return Job::Trade;
  case Pasture:
    return animal ? Job::Shepherd : Job::Auto;
  case Forge:
    return Job::Smith;
  case Barracks:
    return Job::Watch;
  case Range:
    return Job::Archer;
  case Weaver:
    return Job::Weave;
  case Tannery:
    return Job::Tan;
  case Tailor:
    return Job::Tailor;
  case Farm:
    return site.amount ? Job::Food : Job::Sow;
  default:
    return resource(site.kind) ? gathering(material(site.kind)) : Job::Auto;
  }
}
inline Job handJob(const World &w, const TownView &t, const Resident &r, const Object &u,
                   const Object &site, int animal) {
  const auto job = jobAt(site, animal);
  if (job == Job::Cook && site.owner == u.owner && site.id == w.sides[u.owner].base &&
      (r.possessions[Resource::Kit] || t.armour) && jobAllowed(Job::Watch, w.personSeed(u.id)) &&
      t.emergencyDrill(w, u.owner))
    return Job::Watch;
  return job;
}
inline bool stationFree(const World &w, const Object &site) {
  const int places = site.kind == Kind::Town ? garrisonLimit(Kind::Town) : 2;
  int used = 0;
  for (int id : w.actors) {
    const auto &u = w.objects[id];
    if (u.alive() && (u.inside == site.id || (u.stance == Stance::Work && u.order.task == Task::Garrison &&
                                              u.order.target == site.id)))
      if (++used >= places)
        return false;
  }
  return true;
}
// Only checks derived from the resident's private view belong here.
// The host still quotes and locks the exact materials in accept().
enum class HandBlock { None, Busy, Worker, Site, Public, Pay, Planted, Sower, Seed, Occupied, Armour };
inline HandBlock handBlock(const World &w, const TownView &t, const Resident &r, const Object &u,
                           const Object &b, Job job, bool personal = false) {
  if (!u.active() || u.load || u.delay || r.visit.active() || r.agreement.active())
    return HandBlock::Busy;
  if (u.kind != Kind::Worker)
    return HandBlock::Worker;
  if (job == Job::Auto)
    return HandBlock::Site;
  if (personal)
    return harvest(job) && b.kind != Kind::Farm ? HandBlock::None : HandBlock::Public;
  if (job == Job::Sow) {
    if (!b.field.empty())
      return HandBlock::Planted;
    if (b.field.sower)
      return HandBlock::Sower;
    if (std::ranges::none_of(crops, [&](Resource g) {
          return (b.field.plan == Resource::Count || b.field.plan == g) && t.granary[g];
        }))
      return HandBlock::Seed;
  }
  if (!jobAllowed(job, w.personSeed(r.id)))
    return HandBlock::Armour;
  if (!harvest(job) && job != Job::Build && job != Job::Sow && job != Job::Shepherd && job != Job::Trade &&
      !stationFree(w, b))
    return HandBlock::Occupied;
  auto &side = w.sides[u.owner];
  if (!t.shiftPay(r, job, side.stock[3], side.stock[0]).funded())
    return HandBlock::Pay;
  return HandBlock::None;
}
inline Resource loomProduct(const Realm &side, const TownView &t) {
  using enum Resource;
  if (t.market.wanted[Cloth] && t.textiles.stock[Wool] >= 3)
    return Cloth;
  if (t.market.wanted[Dye] && side.stock[0] > int(t.adults.size()) * 2)
    return Dye;
  return Count;
}
Fabrication fittingOrder(const World &, const TownView &, int player, int maker = 0);
} // namespace battle::rts
