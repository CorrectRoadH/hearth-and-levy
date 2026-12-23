#pragma once
#include "town/handwork.hpp"
#include <format>

namespace battle::rts {
struct HandPrompt {
  std::string caption, hint;
  float progress = -1;
};

inline HandPrompt handPrompt(const World &w, const TownView &t, const Object &u, const Interaction &focus) {
  using std::format;
  using enum Resource;
  if (!w.valid(focus.site))
    return {};
  const auto &b = w.objects[focus.site];
  const auto &r = *t.find(u.id);
  const auto &side = w.sides[u.owner];
  const auto &a = r.agreement;
  const auto k = b.kind;
  const auto site = name(k, w.faction(u.owner));
  if(t.hero.outlaw&&focus.ready()){
    if(k==Kind::Camp&&!b.complete())return {"Hold [E]   Build camp","",b.progress()};
    if(k==Kind::Camp)return {"[E]   Store goods or eat","[R]   Offer a recruit two portions"};
    if(k==Kind::Tree||k==Kind::Berries||k==Kind::Rock){
      const int n=r.possessions[k==Kind::Tree?Wood:k==Kind::Rock?Stone:Food];
      return {n>=12?"Bag full":k==Kind::Tree?"Hold [E]   Cut timber":k==Kind::Rock?"Hold [E]   Gather stone":"Hold [E]   Pick berries",
              format("{} of 12 in your bag",n)};
    }
    return {"Hold [E]   Take supplies","Bring the spoils back to camp"};
  }
  const auto target = focus.animal ? "Sheep" : site;
  const bool delivery = u.order.task == Task::Trade || u.order.task == Task::Deposit;
  if (!focus.ready()) {
    float distance = std::max(.1f, focus.gap - focus.reach);
    return {format("{}    /    {:.1f} m closer", target, distance)};
  }
  if (delivery)
    return {format("[E]   {} at {}", u.order.task == Task::Trade ? "Trade" : "Deliver", site)};
  if (u.stance == Stance::Work && a.active()) {
    const float progress = float(a.progress) / std::max(1, a.quota);
    if (harvest(r.job))
      return {format("{}    /    {} of {} {}", a.personal() ? "Personal" : "Town contract", u.load, a.quota,
                     name(a.good)),
              "Release to take a partial load", progress};
    if (r.job == Job::Build)
      return {format("{}    /    {}", b.complete() ? "Repairing" : "Building", site),
              "Hold [E] to keep working", b.complete() ? float(b.hp) / b.maxHp : b.progress()};
    if (r.job == Job::Watch && k == Kind::Town)
      return {format("Militia drill    /    {}%", int(progress * 100)), "Hold [E] to finish", progress};
    return {format("{}    /    {}%", name(r.job), int(progress * 100)), "Hold [E] to finish", progress};
  }
  if (u.stance != Stance::Ready && u.stance != Stance::Sprint)
    return {};
  if (a.active() && r.job == Job::Sow && u.order.target == focus.site)
    return {format("Hold [E]   Resume sowing {}", name(a.good)), "Move to return the seed",
            float(a.progress) / std::max(1, a.quota)};
  auto job = handJob(w, t, r, u, b, focus.animal);
  const auto blocked = handBlock(w, t, r, u, b, job);
  if (blocked == HandBlock::Busy)
    return {"Finish the current action first"};
  if (!building(k)) {
    if (k == Kind::Ore) {
      int mine = w.nearest(u.owner, b.p, Kind::Depot);
      if (!mine || distance(w.objects[mine].p, b.p) > 9)
        return {"Build a mine within 9 m of this seam"};
    }
    if (blocked == HandBlock::Pay)
      return {"Town has no shift funds", "Hold [F]   Gather privately"};
    return {format("{}    /    {} left", site, b.amount),
            "Hold [E]   Gather for town      /      Hold [F]   Gather privately"};
  }
  const bool construction = !b.complete() || b.hp < b.maxHp;
  std::string browse = "[R]   Work orders";
  if (!construction) {
    if (residence(k))
      browse = t.families[r.family].house == b.id ? "[R]   Chest and rest" : "[R]   House";
    if (store(k))
      browse = k == Kind::Town ? "[R]   Town stores and shelter" : "[R]   Town stores";
    if (k == Kind::Market)
      browse = "[R]   Buy, sell or carry freight";
    if (k == Kind::Tailor)
      browse = "[R]   Tailor and clothing orders";
    if ((k == Kind::Range || k == Kind::Barracks) && military(u.kind))
      browse = "[R]   Stand down";
    if (k == Kind::Farm)
      browse = "[R]   Crop plan";
    if (k == Kind::Tower || fortification(k))
      browse = k == Kind::Tower ? "[R]   Watch orders and shelter" : "[R]   Watch orders";
  }
  if (construction && b.complete() &&
      (garrisonLimit(k) || (residence(k) && b.id == t.families[r.family].house)))
    browse = "[R]   Repairs and shelter";
  auto hint = [&](std::string text) { return HandPrompt{std::move(text), browse}; };
  switch (blocked) {
  case HandBlock::Worker:
    return hint(format("{}", site));
  case HandBlock::Pay:
    return hint("Town needs funds for this shift");
  case HandBlock::Planted:
    return hint(format("{} growing    /    {}%", name(b.field.planted), int(b.field.growth(w.tick) * 100)));
  case HandBlock::Sower:
    return hint("Another resident is sowing this field");
  case HandBlock::Seed:
    return hint(b.field.plan == Count
                    ? "No seed left in town stores"
                    : format("No {} seed    /    Choose another crop", name(b.field.plan)));
  case HandBlock::Occupied:
    return hint(format("{}    /    All stations occupied", site));
  case HandBlock::Armour:
    return hint("This resident cannot wear armour");
  default:
    break;
  }
  if (job == Job::Auto) {
    if (k == Kind::Pasture)
      return hint("Face a sheep to shear it");
    if (k == Kind::Depot)
      return hint("Face a nearby seam to mine ore");
    if (k == Kind::Gate)
      return hint(b.gateOpen() ? "Gate open" : "Gate defending the town");
    return hint(format("{}", site));
  }
  if (construction) {
    if (b.complete() && !side.stock[k == Kind::Wall ? 2 : 1])
      return hint(k == Kind::Wall ? "Stone needed for repairs" : "Timber needed for repairs");
    return hint(format("Hold [E]   {} {}", b.complete() ? "Repair" : "Build", site));
  }
  if (job == Job::Trade) {
    if (t.market.office.resident && t.market.office.resident != u.id)
      return hint("Shipment reserved for the trader");
    if (!t.market.open)
      return hint("Market opening");
    if (t.counter.site != b.id)
      return hint("Market");
    if (!t.counter.quantity)
      return hint(t.market.request.quantity ? "Shipment awaiting supplies"
                                            : "Choose a shipment at the freight desk");
    return hint(format("[E]   {} {} {}", t.counter.buy ? "Import" : "Export", t.counter.quantity,
                       name(t.counter.freight)));
  }
  if (job == Job::Shepherd) {
    auto it = std::ranges::find(w.sheep, focus.animal, &Sheep::id);
    if (it == w.sheep.end())
      return hint("Face a sheep to shear it");
    if (it->shearer)
      return hint("Shepherd already assigned");
    if (it->fleece < 100)
      return hint(format("Fleece growing    /    {}%", it->fleece));
    return hint("Hold [E]   Shear sheep");
  }
  if (k == Kind::Farm) {
    if (b.amount)
      return hint(format("Hold [E]   Harvest {}", name(b.field.planted)));
    return hint("Hold [E]   Sow field");
  }
  switch (job) {
  case Job::Smith:{
    auto g=forgeOrder(t,side,side.stock[1],true);
    auto recipe=armRecipe(g);
    if(!recipe)return hint("Sword needs 4 ore and 2 wood");
    std::string text=format("Hold [E]   Make {}",name(g));
    for(auto [n,item]:{std::pair{recipe->ore,Ore},std::pair{recipe->wood,Wood},std::pair{recipe->hide,Hide},
                       std::pair{recipe->cloth,Cloth},std::pair{recipe->leather,Leather}})
      if(n)text+=format("   {} {}",n,name(item));
    return hint(text);
  }
  case Job::Watch:
  case Job::Archer:
    if(!canTrain(t,r,job))return hint(job==Job::Archer?"Bring a bow to the range":"Bring a sword or spear");
    if (k == Kind::Town)
      return hint("Hold [E]   Join the militia");
    return hint(job == Job::Watch ? "Hold [E]   Join the watch" : "Hold [E]   Train as an archer");
  case Job::Cook: {
    if (t.counter.site != b.id)
      return hint("Kitchen");
    const auto batch = mealRecipe(t.counter.crop, t.counter.timber);
    if (!batch.meals) {
      if (!t.counter.timber && t.granary[Fish] >= mealRecipe(Fish, true).measures)
        return hint("Fish needs 1 wood");
      return hint(t.counter.timber ? "Need 3 fish or 4 measures and a spare seed"
                                   : "Need 6 measures and a spare seed, or fish and wood");
    }
    return hint(format("Hold [E]   Cook {}    /    {} {}{}", several(batch.meals, "meal"), batch.measures,
                       name(t.counter.crop), t.counter.timber ? ", 1 wood" : ""));
  }
  case Job::Weave:
    if (loomProduct(side, t) == Cloth)
      return hint("Hold [E]   Weave 2 cloth    /    3 wool");
    if (loomProduct(side, t) == Resource::Dye)
      return hint(side.stock[1] ? "Hold [E]   Make 3 dye    /    2 meals, 1 wood" : "Dye needs 1 wood");
    if (t.market.wanted[Cloth])
      return hint("Weaving needs 3 wool");
    return hint(t.market.wanted[Resource::Dye] ? "Dye needs a food surplus" : "No dye or cloth demand");
  case Job::Tan:
    return hint(!t.textiles.stock[Hide] || !side.stock[1]
                    ? "Leather needs 1 hide and 1 wood"
                    : "Hold [E]   Tan 3 leather    /    1 hide, 1 wood");
  case Job::Tailor: {
    if (!t.market.open)
      return hint("Open a market for clothing orders");
    auto order = fittingOrder(w, t, u.owner, u.id);
    if (!order.wearer)
      return hint("No funded fitting with materials");
    return hint(format("Hold [E]   Sew {}    /    {}",
                       people::cutName(order.item.slot, order.item.style), several(order.price, "coin")));
  }
  default:
    return hint(format("{}", site));
  }
}
} // namespace battle::rts
