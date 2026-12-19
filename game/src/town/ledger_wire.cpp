#include "view.hpp"

namespace battle::rts {
using namespace wire;
namespace {
int bounded(Reader &r, int maximum) {
  auto x = r.integer();
  if (x > uint32_t(maximum))
    throw Error{};
  return int(x);
}
int id(Reader &r) {
  int i = r.small();
  if (i >= maxObjects)
    throw Error{};
  return i;
}

}
void writeStyle(Writer& s,const people::Style& style){
  s.byte(int(style.tier)*16+int(style.pattern));
  s.byte(int(style.dye)*16+int(style.fit)*8+style.cut);
}
people::Style readStyle(Reader& r){
  int a=r.byte(),b=r.byte();
  people::Style style{people::Quality(a>>4),people::Pattern(a&15),people::Dye(b>>4),uint8_t(b&7),people::Body((b>>3)&1)};
  if(!style.valid())throw Error{};
  return style;
}
void writeLedger(Writer& s,const TownView& t){
  s.small(t.control.resident);
  if(t.control.resident){
    s.small(t.control.stamina);
    s.integer(t.control.feedback+1);
    s.byte(int(t.control.result));
  }
  auto life=[&](auto& person){
    s.integer(person.born+1);
    for(int parent:person.parents)s.small(parent);
    auto& skill=person.skills;
    for(int i=0;i<skillCount;i++){
      s.byte(skill.rank[i]|(skill.inherited[i]<<4));s.byte(skill.practice[i]);
    }
  };
  auto bag=[&](const Inventory& inventory){
    for(int n:inventory.amounts)s.integer(n);
  };
  auto item=[&](const Item& piece){
    s.integer(piece.serial);
    if(piece.serial){writeStyle(s,piece.style);s.byte(piece.condition);s.small(piece.maker);}
  };
  auto order=[&](const Request& req){
    s.byte(int(req.slot));if(req.active())writeStyle(s,req.style);
  };
  auto& shop=t.textiles;
  bag(shop.stock);bag(shop.materials);
  bag(t.granary);
  for(int n:{t.sowings,t.harvests,t.mealsCooked})s.integer(n);
  for(int n:shop.demand)s.small(n);
  for(int n:shop.customers)s.small(n);
  for(int n:shop.tiers)s.small(n);
  for(int n:{shop.nextItem,shop.made,shop.shorn,shop.births})s.integer(n);
  for(int n:{t.heldCoins,t.heldMeals,t.nextFamily,t.nextTicket})s.integer(n);
  s.byte(int(t.charter));
  auto& watch=t.watch;
  s.byte(watch.guards);s.byte(watch.archers);s.small(watch.focus);
  s.integer(watch.contact+1);s.small(watch.hostiles);s.point(watch.lastSeen);
  for(int n:t.bonus)s.byte(n);
  const auto& m=t.market;
  for(auto* inventory:{&m.goal,&m.wanted,&m.offered,&m.price,&m.postBuy,&m.postSell,&m.household})bag(*inventory);
  s.byte(m.open);s.byte(m.automatic);
  s.byte(int(m.request.good));s.byte(m.request.quantity);s.byte(m.request.buy);
  s.byte(m.request.partner+1);s.small(m.request.serial);s.integer(m.nextOffer);
  for(auto& lot:m.listings){
    s.byte(int(lot.good));s.small(lot.serial);s.small(lot.market);s.byte(lot.quantity);s.byte(lot.price);
  }
  const auto& office=m.office;
  s.small(office.resident);s.byte(int(office.domestic));s.byte(int(office.foreign));
  s.integer(office.collected);s.integer(office.spent);s.integer(office.receipts);
  s.byte(int(t.plans.size()));
  for(auto& plan:t.plans){
    s.byte(int(plan.kind));s.point(plan.site);
    if(plan.kind==Kind::Wall){s.byte(plan.sections);s.point(plan.along);}
  }
  s.small(int(t.homes.size()));
  for(auto& home:t.homes){s.small(home.house);s.integer(home.family);bag(home.stock);}
  s.small(int(t.families.size()));
  for(auto& f:t.families){
    s.integer(f.id);s.small(f.house);
    for(int n:{f.coins,f.pantry,f.births,f.firewood,f.held,f.clothingHeld})s.integer(n);
    s.byte(f.memory);s.byte(f.hunger);s.byte(f.cold);
    s.byte(f.policy.meals);s.byte(f.policy.fuel);s.byte(f.policy.savings);s.byte(int(f.policy.trade));
    s.byte(int(f.children.size()));
    for(auto& child:f.children)life(child);
    bag(f.inheritance);
    for(size_t i=0;i<f.spares.size();i++){
      auto& piece=f.spares[i];item(piece);
      if(piece.serial&&int(piece.style.fit)!=int(i)/people::garmentCount)throw Error{};
    }
  }
  s.small(int(t.adults.size()));
  for(auto& r:t.adults){
    s.small(r.id);s.small(r.family);
    s.byte(int(r.post.duty));s.small(r.post.site);s.integer(r.post.until);s.integer(r.nextPay);s.integer(r.unpaidSince);
    s.byte(int(r.job));s.byte(int(r.choice));s.byte(int(r.preference));s.byte(r.personalKit);
    s.small(r.workplace);
    for(int n:{r.since,r.manualUntil,r.freeUntil,r.services,r.outings,r.lastOuting+1,r.earned,r.credit})s.integer(n);
    life(r);
    s.integer(r.deliverySince+1);s.integer(r.tradeAfter);
    auto& v=r.visit;
    s.byte(int(v.action));
    if(v.active()){
      s.small(v.house);s.small(v.destination);s.integer(v.due);s.integer(v.insideSince+1);
      s.integer(v.buyer);s.byte(v.automatic);s.byte(v.returning);
      if(v.changing()){s.byte(int(v.slot));item(v.garment);}
      else{s.byte(int(v.good));s.byte(v.quantity);s.small(v.payment);s.small(v.levy);}
    }
    bag(r.possessions);
    for(auto& piece:r.clothes)item(piece);
    order(r.preferenceOrder);order(r.want);s.integer(r.fitting);s.integer(r.budget);
    const auto& a=r.agreement;
    s.byte(int(a.pact));
    if(a.active()){
      s.byte(int(a.stage));s.byte(int(a.good));
      for(int n:{a.ticket,a.begin,a.due})s.integer(n);
      s.small(a.quota);s.small(a.progress);s.byte(a.coins);s.byte(a.meals);s.byte(a.price);
      s.byte(a.wood);s.byte(a.ore);s.byte(a.kit);s.byte(a.ownKit);s.integer(a.client);s.byte(a.partner+1);
      if(production(r.job)){
        auto& c=a.craft;
        bag(c.inputs);s.integer(c.animal);s.small(c.wearer);s.integer(c.customer);s.small(c.price);
        order(c.item);
      }
    }
  }
  s.byte(int(t.history.size()));
  for(auto& h:t.history){
    s.integer(h.tick);s.integer(h.ticket);s.small(h.resident);s.integer(h.family);s.integer(h.otherFamily);
    s.byte(int(h.reason));s.byte(int(h.good));s.integer(h.quantity);s.integer(h.coins);
  }
}
void readLedger(Reader& r,TownView& t,int tick,int limit,const SkillRules& rules){
  auto life=[&](auto& person){
    person.born=bounded(r,tick+1)-1;
    for(int& parent:person.parents)parent=id(r);
    auto& skill=person.skills;
    for(int i=0;i<skillCount;i++){
      int bits=r.byte();
      skill.rank[i]=uint8_t(bits&15);skill.inherited[i]=uint8_t(bits>>4);skill.practice[i]=r.byte();
    }
    if(!skill.valid(rules))throw Error{};
    if(person.born>=0&&(!person.parents[0]||!person.parents[1]||person.parents[0]==person.parents[1]))throw Error{};
  };
  t.control={};
  t.control.resident=id(r);
  if(t.control.resident){
    t.control.stamina=r.small();
    t.control.feedback=bounded(r,tick+1)-1;
    t.control.result=Result(r.byte());
    if(t.control.stamina>drive::full||t.control.result>=Result::Count)throw Error{};
  }
  auto count=[&](){return bounded(r,1000000000);};
  auto flag=[&](){int bit=r.byte();if(bit>1)throw Error{};return bit==1;};
  auto bag=[&](Inventory& inventory){
    for(int& n:inventory.amounts)n=count();
  };
  auto& shop=t.textiles;
  bag(shop.stock);bag(shop.materials);
  bag(t.granary);
  t.sowings=count();t.harvests=count();t.mealsCooked=count();
  for(int g=0;g<int(Resource::Count);g++)if(t.granary[Resource(g)]&&!crop(Resource(g)))throw Error{};
  for(int& n:shop.demand){n=r.small();if(n>limit)throw Error{};}
  for(int& n:shop.customers){n=r.small();if(n>limit)throw Error{};}
  for(int& n:shop.tiers){n=r.small();if(n>limit)throw Error{};}

  shop.nextItem=count();shop.made=count();shop.shorn=count();shop.births=count();
  if(!shop.nextItem)throw Error{};
  auto item=[&](Item& piece){
    piece={};piece.serial=bounded(r,shop.nextItem-1);
    if(piece.serial){
      piece.style=readStyle(r);piece.condition=r.byte();piece.maker=id(r);
      if(piece.condition>100)throw Error{};
    }
  };
  auto order=[&](Request& req){
    req={};req.slot=people::Slot(r.byte());
    if(req.slot>people::Slot::Count)throw Error{};
    if(req.active())req.style=readStyle(r);
  };
  t.heldCoins=count();t.heldMeals=count();t.nextFamily=count();t.nextTicket=count();
  t.charter=Charter(r.byte());
  auto& watch=t.watch;
  watch.guards=r.byte();watch.archers=r.byte();watch.focus=id(r);
  watch.contact=bounded(r,tick+1)-1;watch.hostiles=r.small();watch.lastSeen=r.point();
  if(watch.guards+watch.archers>limit||watch.hostiles>players*limit)throw Error{};
  if(!t.nextFamily||!t.nextTicket||t.charter>=Charter::Count)throw Error{};
  for(auto& n:t.bonus){n=r.byte();if(n>5)throw Error{};}
  auto& m=t.market;
  for(auto* inventory:{&m.goal,&m.wanted,&m.offered,&m.price,&m.postBuy,&m.postSell,&m.household})bag(*inventory);
  m.open=flag();m.automatic=flag();
  m.request.good=Resource(r.byte());m.request.quantity=r.byte();m.request.buy=flag();
  if(!merchandise(m.request.good)||m.request.quantity>18)throw Error{};
  m.request.partner=int(r.byte())-1;m.request.serial=r.small();m.nextOffer=bounded(r,65536);
  if(m.request.partner>=players||m.nextOffer<1)throw Error{};
  for(auto& lot:m.listings){
    lot.good=Resource(r.byte());lot.serial=r.small();lot.market=id(r);lot.quantity=r.byte();lot.price=r.byte();
    if(!merchandise(lot.good)||lot.quantity>18||lot.price>25||
       (lot.serial&&(!lot.market||!lot.quantity||!lot.price)))throw Error{};
  }
  if(m.request.partner>=0&&(!m.request.serial||m.listings[m.request.partner].serial!=m.request.serial))
    throw Error{};
  auto& office=m.office;
  office.resident=id(r);office.domestic=TradePolicy(r.byte());office.foreign=TradePolicy(r.byte());
  office.collected=count();office.spent=count();office.receipts=count();
  if(office.domestic>=TradePolicy::Count||office.foreign>=TradePolicy::Count)throw Error{};
  int plans=r.byte();
  if(plans>t.planLimit)throw Error{};
  t.plans.resize(plans);
  for(auto& plan:t.plans){
    plan={};plan.kind=Kind(r.byte());
    if(!building(plan.kind))throw Error{};
    plan.site=r.point();
    if(plan.kind==Kind::Wall){
      plan.sections=r.byte();plan.along=r.point();
      if(plan.sections<1||plan.sections>Proposal::maximum||std::abs(plan.along.sq()-1.f)>.0001f)throw Error{};
      auto end=plan.at(plan.sections-1);
      if(std::abs(end.x)>edge||std::abs(end.z)>edge)throw Error{};
    }
  }
  int homes=r.small();
  if(homes>=maxObjects)throw Error{};
  t.homes.resize(homes);
  int lastHouse=0;
  for(auto& h:t.homes){
    h.house=id(r);h.family=bounded(r,t.nextFamily-1);bag(h.stock);
    if(h.house<=lastHouse)throw Error{};
    for(int i=0;i<int(Resource::Count);++i){
      auto g=Resource(i);
      if(h.stock[g]&&(!h.family||!merchandise(g)||h.stock[g]>108))throw Error{};
    }
    lastHouse=h.house;
  }
  int families=r.small();
  if(families>limit)throw Error{};
  t.families.resize(families);
  int previous=0,children=0;
  for(auto& f:t.families){
    f.id=bounded(r,t.nextFamily-1);f.house=id(r);
    f.coins=count();f.pantry=count();f.births=count();f.firewood=count();f.held=count();f.clothingHeld=count();
    f.memory=r.byte();f.hunger=r.byte();f.cold=r.byte();
    f.policy={r.byte(),r.byte(),r.byte(),Shopping(r.byte())};
    if(!f.policy.valid()||f.cold>3)throw Error{};
    int n=r.byte();
    if(f.id<=previous||n>6||f.memory>100||f.hunger>8)throw Error{};
    previous=f.id;children+=n;
    f.children.resize(n);
    for(auto& child:f.children){
      life(child);
      if(child.born<0||child.skills.rank!=child.skills.inherited)throw Error{};
    }
    bag(f.inheritance);
    for(size_t i=0;i<f.spares.size();i++){
      auto& piece=f.spares[i];item(piece);
      if(piece.serial&&int(piece.style.fit)!=int(i)/people::garmentCount)throw Error{};
    }
    if(f.inheritance[Resource::Gold])throw Error{};
  }
  int adults=r.small();
  if(adults+children>limit)throw Error{};
  t.adults.resize(adults);
  int heldCoins=0,heldMeals=0;
  std::vector<int> privateFunds(families),clothFunds(families);
  previous=0;
  for(auto& person:t.adults){
    person.id=id(r);person.family=r.small();
    person.post.duty=Duty(r.byte());person.post.site=id(r);
    person.post.until=bounded(r,tick+Community::day);person.nextPay=bounded(r,tick+Community::day);person.unpaidSince=bounded(r,tick);
    if(person.post.duty>=Duty::Count)throw Error{};
    person.job=Job(r.byte());person.choice=Job(r.byte());person.preference=Job(r.byte());person.personalKit=flag();
    person.workplace=id(r);
    if(person.id<=previous||person.family>=families||person.job>=Job::Count||
       person.choice>=Job::Explore||person.preference>=Job::Count)throw Error{};
    previous=person.id;
    person.since=bounded(r,tick);
    person.manualUntil=bounded(r,tick+Community::day);
    person.freeUntil=bounded(r,tick+Community::day);
    person.services=count();person.outings=count();person.lastOuting=bounded(r,tick+1)-1;
    person.earned=count();person.credit=bounded(r,4199);
    life(person);
    person.deliverySince=bounded(r,tick+1)-1;person.tradeAfter=bounded(r,tick+Community::day);
    auto& v=person.visit;
    v={};v.action=Allocation(r.byte());
    if(v.action>Allocation::Count)throw Error{};
    if(v.active()){
      v.house=id(r);v.destination=id(r);v.due=bounded(r,tick+Community::day);v.insideSince=bounded(r,tick+1)-1;
      v.buyer=bounded(r,t.nextFamily-1);v.automatic=flag();v.returning=flag();
      if(!v.destination||!v.due||(v.reservesRoom()&&!v.house))throw Error{};
      using enum Allocation;
      if((v.action==Neighbour)!=(v.buyer!=0)||
        (v.buyer&&(!t.household(v.buyer)||t.families[person.family].id==v.buyer))||
        (v.returning&&v.action!=ProvisionHome&&v.action!=Restock&&v.action!=Neighbour)||
        ((v.action==Restock||v.action==Neighbour)&&!v.automatic)||
        (v.automatic&&v.action!=Restock&&v.action!=Neighbour&&v.action!=Buy&&v.action!=Sell&&v.action!=Deposit))throw Error{};
      if(v.changing()){
        v.slot=people::Slot(r.byte());item(v.garment);
        if(!v.garment.serial||v.slot>=people::Slot::Count)throw Error{};
      }else{
        v.good=Resource(r.byte());v.quantity=r.byte();v.payment=r.small();v.levy=r.small();
        if(v.levy&&(v.levy>v.payment||v.good==Resource::Food||crop(v.good)||
           (v.action!=Sell&&v.action!=Neighbour)))throw Error{};
        bool sale=v.action==Buy||v.action==Sell||v.action==Neighbour;
        if((v.action==Restock||v.action==Neighbour)&&v.good!=Resource::Food&&v.good!=Resource::Wood)throw Error{};
        if(!merchandise(v.good)||v.quantity<1||v.quantity>108||v.payment>25*v.quantity||
           (v.action!=Restock&&(v.payment>0)!=sale))throw Error{};
      }
    }
    bag(person.possessions);
    for(auto& piece:person.clothes)item(piece);
    order(person.preferenceOrder);order(person.want);
    person.fitting=bounded(r,t.nextTicket-1);person.budget=count();
    if(person.possessions[Resource::Gold])throw Error{};
    auto& a=person.agreement;
    a={};a.pact=Pact(r.byte());
    if(a.pact>=Pact::Count)throw Error{};
    if(a.active()){
      a.stage=Delivery(r.byte());a.good=Resource(r.byte());
      a.ticket=bounded(r,t.nextTicket-1);a.begin=bounded(r,tick);a.due=bounded(r,tick+Community::day);
      a.quota=r.small();a.progress=r.small();a.coins=r.byte();a.meals=r.byte();a.price=r.byte();
      a.wood=r.byte();a.ore=r.byte();a.kit=flag();a.ownKit=flag();
      a.client=bounded(r,t.nextFamily-1);a.partner=int(r.byte())-1;
      if(production(person.job)){
        auto& c=a.craft;
        bag(c.inputs);c.animal=count();c.wearer=id(r);c.customer=bounded(r,t.nextFamily-1);c.price=r.small();
        order(c.item);
        if(c.wearer){
          auto* f=t.household(c.customer);
          if(!f||person.job!=Job::Tailor||!c.item.active()||c.price>512||c.inputs!=recipe(c.item))throw Error{};
          clothFunds[f-t.families.data()]+=c.price;
        }
      }
      if(a.stage>=Delivery::Count||a.good>=Resource::Count||!a.ticket||a.due<a.begin||
         a.partner>=players||a.meals>1||(a.ownKit&&!a.kit)||a.wood>6||a.ore>4)throw Error{};
      if(a.pact==Pact::Household){
        auto* f=t.household(a.client);
        if(!f||a.meals||a.coins>16||!a.coins||a.coins!=a.price*a.quota||
          (a.good!=Resource::Food&&a.good!=Resource::Wood))throw Error{};
        privateFunds[f-t.families.data()]+=a.coins;
        continue;
      }
      if(a.client||a.coins>8||(a.coins>0)!=(a.pact==Pact::Wage)||(a.meals>0)!=(a.pact==Pact::Service)||
         a.wood>6||a.ore>4||(a.ownKit&&!a.kit))throw Error{};
      heldCoins+=a.coins;heldMeals+=a.meals;
    }
  }
  for(int i=0;i<families;i++)if(t.families[i].held!=privateFunds[i]||
    t.families[i].clothingHeld!=clothFunds[i])throw Error{};
  for(auto& person:t.adults)if(int buyer=person.agreement.craft.wearer){
    auto* customer=t.find(buyer);
    if(!customer||customer->fitting!=person.agreement.ticket)throw Error{};
  }
  if(office.resident&&!t.find(office.resident))throw Error{};
  if(t.control.resident&&!t.find(t.control.resident))throw Error{};
  if(heldCoins!=t.heldCoins||heldMeals!=t.heldMeals)throw Error{};
  int entries=r.byte();
  if(entries>t.historyLimit)throw Error{};
  t.history.resize(entries);
  for(auto& h:t.history){
    h.tick=bounded(r,tick);h.ticket=bounded(r,t.nextTicket-1);
    h.resident=id(r);h.family=bounded(r,t.nextFamily-1);h.otherFamily=bounded(r,t.nextFamily-1);
    h.reason=Entry(r.byte());h.good=Resource(r.byte());h.quantity=count();h.coins=count();
    if(h.reason>=Entry::Count||h.good>=Resource::Count)throw Error{};
  }
}
} // namespace battle::rts
