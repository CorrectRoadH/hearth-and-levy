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

void writeErrand(Writer& s,const Errand& e) {
  s.byte(int(e.stage));
  if(e.stage==ErrandStage::None)return;
  s.byte(int(e.kind));s.byte(int(e.good));s.integer(e.serial);s.small(e.resident);s.small(e.site);
  s.byte(e.goal);s.byte(e.progress);s.byte(e.reward);s.integer(e.until);
}
Errand readErrand(Reader& r,int tick){
  Errand e;
  e.stage=ErrandStage(r.byte());
  if(e.stage==ErrandStage::None)return e;
  e.kind=ErrandKind(r.byte());e.good=Resource(r.byte());
  e.serial=bounded(r,tick);e.resident=id(r);e.site=id(r);
  e.goal=r.byte();e.progress=r.byte();e.reward=r.byte();e.until=bounded(r,tick+Community::day);
  if(e.stage>=ErrandStage::Count||e.kind==ErrandKind::None||e.kind>=ErrandKind::Count||
     e.good>=Resource::Count||!e.serial||!e.goal||e.goal>78||e.progress>e.goal||
     !e.reward||e.reward>10||e.until<=tick||
     (e.stage==ErrandStage::Offered&&(e.resident||e.progress||!e.site))||
     (e.stage!=ErrandStage::Offered&&!e.resident)||
     (!e.site&&e.kind!=ErrandKind::Supply)||
     (e.stage==ErrandStage::Paid&&e.progress!=e.goal)||
     (e.kind==ErrandKind::Supply&&warIndex(e.good)<0))throw Error{};
  return e;
}
void writeLeader(Writer& s,const Leadership& l){
  s.small(l.resident);s.integer(l.serial);s.byte(int(l.reason));
  for(int n:{int(l.goal),int(l.current),int(l.style),int(l.penalty),l.trust,l.reward,l.tax})s.byte(n);
  s.byte(l.budget.rate);s.byte(l.budget.bonus);s.small(l.budget.reserve);s.byte(int(l.budget.reason));
  for(int n:{l.target,l.progress,l.until,l.supporters,l.refusals,l.bonuses,l.taxes,l.fines,l.duties,l.completed})
    s.integer(n);
}
Leadership readLeader(Reader& r,int tick,int limit){
  Leadership l;
  l.resident=id(r);l.serial=bounded(r,1000000000);l.reason=GoalReason(r.byte());
  l.goal=TownGoal(r.byte());l.current=TownGoal(r.byte());l.style=LeadershipStyle(r.byte());
  l.penalty=Penalty(r.byte());l.trust=r.byte();l.reward=r.byte();l.tax=r.byte();
  auto& b=l.budget;
  b.rate=r.byte();b.bonus=r.byte();b.reserve=r.small();b.reason=BudgetReason(r.byte());
  const bool offering=b.reason==BudgetReason::Food||b.reason==BudgetReason::Threat||
                      b.reason==BudgetReason::Behind||b.reason==BudgetReason::Trust;
  const bool vacant=!l.resident&&l.style==LeadershipStyle::Entrust;
  if(b.rate>l.tax||b.rate%5||b.bonus>l.reward||b.reserve>limit*8||b.reason>=BudgetReason::Count||
     (b.bonus>0)!=offering||(l.entrusted()?b.reserve<12:(b.reserve||b.reason!=BudgetReason::Steady||(!vacant&&b.rate))))throw Error{};
  l.target=bounded(r,2*limit+15);l.progress=bounded(r,l.target);l.until=bounded(r,tick+Community::day);
  l.supporters=bounded(r,limit);l.refusals=bounded(r,1000000000);l.bonuses=bounded(r,1000000000);
  l.taxes=bounded(r,1000000000);l.fines=bounded(r,1000000000);l.duties=bounded(r,limit);l.completed=bounded(r,1000000000);
  if(l.reason>=GoalReason::Count||l.goal>=TownGoal::Count||l.current>=TownGoal::Count||l.style>=LeadershipStyle::Count||
     l.penalty>=Penalty::Count||l.trust>100||l.reward<1||l.reward>5||l.tax>40||l.tax%5||
     (l.entrusted()&&((b.reason==BudgetReason::Complete)!=(l.progress==l.target)))||
     (l.resident&&!l.until)||
     (l.until&&(!l.serial||!l.target||l.current==TownGoal::Auto||
                (l.progress<l.target&&l.goal!=TownGoal::Auto&&l.goal!=l.current)))||
     (!l.until&&(l.target||l.current!=TownGoal::Auto)))throw Error{};
  return l;
}

void writeCouncil(Writer& s, const WarCouncil& c) {
  s.byte(int(c.policy)); s.byte(int(c.stage)); s.byte(int(c.block)); s.byte(int(c.outcome));
  for (const auto& d : c.demand) {
    s.integer(d.required); s.integer(d.available); s.integer(d.arriving);
    s.byte(d.support); s.byte(d.pressure);
  }
  for (const auto& n : c.incoming) {
    s.integer(n.tick);
    if(n.tick){ s.byte(int(n.good)); s.byte(n.quantity); }
  }
  int signedWith=0;
  for(int i=0;i<players;++i)if(c.treaties[i].until)signedWith|=1<<i;
  s.byte(signedWith);
  for(const auto& treaty:c.treaties)if(treaty.until) {
    s.byte(int(treaty.good)); s.byte(treaty.quantity);
    s.integer(treaty.until); s.byte(int(treaty.handover));
  }
  s.byte(int(c.reason)); s.byte(c.rival+1);
  if (c.rival >= 0) { s.byte(int(c.site)); s.point(c.objective); }
  s.integer(c.serial); s.integer(c.since); s.integer(c.until); s.byte(c.approved);
  s.small(c.observed+1); s.byte(c.minimum); s.byte(c.pledged);
  s.byte(c.ready); s.byte(c.reserve); s.byte(c.sent); s.byte(c.away);
  s.small(c.carried); s.small(c.delivered); s.integer(c.declarations);
}
WarCouncil readCouncil(Reader& r, int tick, int limit) {
  WarCouncil c;
  c.policy=WarPolicy(r.byte()); c.stage=WarStage(r.byte());
  c.block=WarBlock(r.byte()); c.outcome=WarOutcome(r.byte());
  if(c.policy>=WarPolicy::Count||c.stage>=WarStage::Count||c.block>=WarBlock::Count||
     c.outcome>=WarOutcome::Count)throw Error{};
  for(auto& d:c.demand){
    d.required=bounded(r,1000000000); d.available=bounded(r,1000000000);
    d.arriving=bounded(r,1000000000); d.support=r.byte(); d.pressure=r.byte();
    if(d.support>limit||d.pressure>100)throw Error{};
  }
  for(auto& n:c.incoming){
    n.tick=bounded(r,tick);
    if(n.tick){
      n.good=Resource(r.byte()); n.quantity=r.byte();
      if(warIndex(n.good)<0||n.quantity>WarCouncil::termsLimit)throw Error{};
    }
  }
  const int signedWith=r.byte();
  if(signedWith>=(1<<players))throw Error{};
  for(int i=0;i<players;++i)if(signedWith&(1<<i)) {
    auto& treaty=c.treaties[i];
    treaty.good=Resource(r.byte()); treaty.quantity=r.byte();
    treaty.until=bounded(r,tick+2*Community::day); treaty.handover=Handover(r.byte());
    if(warIndex(treaty.good)<0||!treaty.quantity||treaty.quantity>WarCouncil::termsLimit||
       treaty.until<=2*Community::day||treaty.handover>=Handover::Count||
       (treaty.until<=tick&&treaty.handover==Handover::Reserved)||
       (treaty.until>tick&&c.incoming[i].tick))throw Error{};
  }
  c.reason=Resource(r.byte()); c.rival=int(r.byte())-1;
  if(c.rival>=players||(c.reason!=Resource::Count&&!c.cause())||
     (c.stage!=WarStage::Peace&&!c.cause())||(c.declared()&&c.rival<0))throw Error{};
  if(c.rival>=0){
    c.site=Kind(r.byte()); c.objective=r.point();
    if(!store(c.site)&&c.site!=Kind::Market)throw Error{};
  }
  c.serial=bounded(r,tick); c.since=bounded(r,tick);
  const int days=c.stage==WarStage::Recover&&c.outcome==WarOutcome::Treaty?2:1;
  c.until=bounded(r,tick+days*Community::day);
  auto consent=r.byte(); if(consent>1)throw Error{};
  c.approved=consent!=0;
  c.observed=r.small()-1; c.minimum=r.byte(); c.pledged=r.byte();
  if(c.observed>players*limit||c.minimum<WarCouncil::minimumForce||c.minimum>limit)throw Error{};
  c.ready=r.byte(); c.reserve=r.byte(); c.sent=r.byte(); c.away=r.byte();
  c.carried=r.small(); c.delivered=r.small(); c.declarations=bounded(r,tick);
  if(c.ready>limit||c.reserve>c.ready||c.sent>limit||c.away>c.sent||
     c.carried>c.away*WarCouncil::carryLimit||
     c.carried+c.delivered>c.sent*WarCouncil::carryLimit)throw Error{};
  // Sent is the original mandate. The active party can shrink at any
  // tick, including between a casualty and the next council meeting.
  using enum WarStage;
  if((c.stage==Peace&&c.reason!=Resource::Count)||
     (c.stage<Petition&&(c.rival>=0||c.serial))||(c.stage>=Petition&&!c.serial)||
     (c.stage!=Petition&&c.block!=WarBlock::None)||
     (c.approved&&(c.stage<Petition||c.stage>March))||
     ((c.rival<0)!=(c.observed<0))||(c.stage<=Petition&&c.sent)||
     ((c.stage==Collect)!=(c.pledged>0))||c.pledged>WarCouncil::termsLimit||
     (c.stage==Collect&&(c.rival<0||!c.declarations||c.sent<c.minimum||c.away>2))||
     (c.outcome==WarOutcome::Treaty&&(c.stage<Return||c.rival<0||c.carried+c.delivered>WarCouncil::termsLimit))||
     (c.stage==Scout&&c.sent!=1)||(c.declared()&&(!c.declarations||c.sent<c.minimum))||
     (!c.active()&&c.away)||(c.carried&&c.stage!=Return)||(c.delivered&&c.stage<Return))throw Error{};
  return c;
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
    const auto& q=t.counter;
    s.small(q.site);
    if(q.site){
      s.byte(int(q.crop));s.byte(q.timber);
      s.byte(int(q.freight));s.byte(q.quantity);s.byte(q.buy);
      const bool desk=q.lines[int(Resource::Food)].buyPrice!=0;
      s.byte(desk);
      if(desk)for(auto g:goods){
        const auto& line=q.lines[int(g)];
        s.byte(line.buy);s.byte(line.buyPrice);s.byte(line.sell);s.byte(line.sellPrice);
      }
    }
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
    static_assert(int(Resource::Count)<32);
    uint32_t flags=0;
    for(size_t i=0;i<inventory.amounts.size();++i)if(inventory.amounts[i])flags|=1u<<i;
    s.integer(flags);
    for(int n:inventory.amounts)if(n)s.integer(n);
  };
  auto issue=[&](const EquipmentIssue& q){
    s.byte(armBits(q.pieces));if(!q.pieces.empty())s.byte(q.borrowed);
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
  bag(t.granary);bag(t.armoury);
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
  auto& scout=t.survey;
  s.integer(scout.returned);
  if(scout.returned){
    s.integer(scout.observed);s.small(scout.resident);s.point(scout.point);
    s.small(scout.hostiles);s.byte(int(scout.site));s.byte(scout.owner+1);s.byte(scout.turnedBack);
  }
  for(const auto& link:t.borders){
    s.byte(int(link.proposed)|(int(link.invited)<<1)|(int(link.policy)<<2));
    for(int n:{link.until,link.visits,link.meetings,link.purchases,link.moved,link.arrivals})s.integer(n);
  }
  writeCouncil(s,t.war);
  writeErrand(s,t.errand);
  writeLeader(s,t.leader);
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
    if(fortification(plan.kind)){s.byte(plan.sections);s.point(plan.along);}
  }
  s.small(int(t.homes.size()));
  for(auto& home:t.homes){s.small(home.house);s.integer(home.family);bag(home.stock);}
  s.small(int(t.families.size()));
  for(auto& f:t.families){
    s.integer(f.id);s.small(f.house);
    for(int n:{f.coins,f.pantry,f.births,f.firewood,f.held,f.clothingHeld})s.integer(n);
    const auto& civic=f.civic;
    s.byte(civic.trust);s.integer(civic.levy);s.integer(civic.nextCall);s.byte(civic.duty);
    for(int n:{civic.taxes,civic.waived,civic.fines,civic.rewards,civic.refusals,civic.served,civic.pardoned})s.integer(n);
    s.byte(f.memory);s.byte(f.hunger);s.byte(f.cold);
    for(auto n:f.grievance)s.byte(n);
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
    s.byte(int(r.post.duty));if(r.post.duty==Duty::Expedition)s.byte(r.post.spoils);s.small(r.post.site);s.integer(r.post.until);s.integer(r.nextPay);s.integer(r.unpaidSince);
    s.byte(int(r.job));s.byte(int(r.choice));s.byte(int(r.preference));issue(r.equipped);
    s.byte(r.marchOwed);
    s.integer(r.wayfarerUntil);s.byte(int(r.trip.stage));
    if(r.trip.active()){s.byte(r.trip.partner);s.small(r.trip.site);s.integer(r.trip.until);}
    s.integer(r.pocket);s.small(r.offences);s.integer(r.debt);s.integer(r.deadline);
    s.byte(int(r.fieldRole)|(r.equipping?16:0)|(r.directed?32:0));
    s.small(r.workplace);
    for(int n:{r.since,r.manualUntil,r.freeUntil,r.services,r.outings,r.lastOuting+1,r.earned,r.credit})s.integer(n);
    life(r);
    s.integer(r.deliverySince+1);s.integer(r.tradeAfter);
    auto& v=r.visit;
    s.byte(int(v.action));
    if(v.active()){
      s.small(v.house);s.small(v.destination);s.integer(v.due);s.integer(v.insideSince+1);
      s.integer(v.buyer);s.byte(v.automatic);s.byte(v.returning);s.byte(v.individual);
      if(v.changing()){s.byte(int(v.slot));item(v.garment);}
      else{s.byte(int(v.good));s.byte(v.quantity);s.small(v.payment);s.small(v.levy);}
    }
    bag(r.possessions);
    for(auto& piece:r.clothes)item(piece);
    order(r.preferenceOrder);order(r.want);s.integer(r.fitting);s.integer(r.budget);s.small(r.commissionLimit);
    const auto& a=r.agreement;
    s.byte(int(a.pact));
    if(a.active()){
      s.byte(int(a.stage));s.byte(int(a.good));
      for(int n:{a.ticket,a.begin,a.due})s.integer(n);
      s.small(a.quota);s.small(a.progress);s.byte(a.coins);s.byte(a.meals);s.byte(a.share);s.byte(a.price);
      s.byte(a.premium);s.byte(a.conscripted);
      s.byte(a.wood);s.byte(a.ore);issue(a.issue);s.integer(a.client);s.byte(a.partner+1);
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
  auto flag=[&](){int bit=r.byte();if(bit>1)throw Error{};return bit==1;};
  t.control={};t.counter={};
  t.control.resident=id(r);
  if(t.control.resident){
    t.control.stamina=r.small();
    t.control.feedback=bounded(r,tick+1)-1;
    t.control.result=Result(r.byte());
    if(t.control.stamina>drive::full||t.control.result>=Result::Count)throw Error{};
    auto& q=t.counter;
    q.site=id(r);
    if(q.site){
      q.crop=Resource(r.byte());q.timber=flag();
      q.freight=Resource(r.byte());q.quantity=r.byte();q.buy=flag();
      if((q.crop!=Resource::Count&&!mealRecipe(q.crop,q.timber).meals)||q.quantity>Realm::guildCart||
         (q.quantity?!merchandise(q.freight):q.freight!=Resource::Count))throw Error{};
      if(flag())for(auto g:goods){
        auto& line=q.lines[int(g)];
        line={r.byte(),r.byte(),r.byte(),r.byte()};
        if(line.buy>18||line.sell>18||!line.buyPrice||!line.sellPrice||line.buyPrice>25||line.sellPrice>25)
          throw Error{};
      }
    }
  }
  auto count=[&](){return bounded(r,1000000000);};
  auto bag=[&](Inventory& inventory){
    uint32_t flags=r.integer();
    if(flags>>int(Resource::Count))throw Error{};
    for(size_t i=0;i<inventory.amounts.size();++i)
      inventory.amounts[i]=flags&(1u<<i)?count():0;
  };
  auto issue=[&](EquipmentIssue& q){
    q.pieces=readArms(r.byte());q.borrowed=q.pieces.empty()?0:r.byte();
    if(!q.valid())throw Error{};
  };
  auto& shop=t.textiles;
  bag(shop.stock);bag(shop.materials);
  bag(t.granary);bag(t.armoury);
  t.sowings=count();t.harvests=count();t.mealsCooked=count();
  for(int g=0;g<int(Resource::Count);g++)if(t.granary[Resource(g)]&&!ingredient(Resource(g)))throw Error{};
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
  t.survey={};
  auto& scout=t.survey;
  scout.returned=bounded(r,tick);
  if(scout.returned){
    scout.observed=bounded(r,scout.returned);scout.resident=id(r);scout.point=r.point();
    scout.hostiles=r.small();scout.site=Kind(r.byte());scout.owner=r.byte()-1;scout.turnedBack=flag();
    if(!scout.observed||!scout.resident||scout.hostiles>players*limit||scout.site>Kind::Count||
       scout.owner>=owners||std::abs(scout.point.x)>edge||std::abs(scout.point.z)>edge||
       (scout.site!=Kind::Count&&!resource(scout.site)&&!building(scout.site)&&scout.site!=Kind::Post))throw Error{};
  }
  for(auto& link:t.borders){
    int bits=r.byte();
    link.proposed=(bits&1)!=0;link.invited=(bits&2)!=0;link.policy=Travel(bits>>2);
    if(link.policy>=Travel::Count||(!link.signedPact()&&link.policy!=Travel::Stay))throw Error{};
    link.until=bounded(r,tick+Community::day);
    link.visits=count();link.meetings=count();link.purchases=count();link.moved=count();link.arrivals=count();
  }
  t.war=readCouncil(r,tick,limit);
  t.errand=readErrand(r,tick);
  t.leader=readLeader(r,tick,limit);
  if(!t.nextFamily||!t.nextTicket||t.charter>=Charter::Count)throw Error{};
  for(auto& n:t.bonus){n=r.byte();if(n>5)throw Error{};}
  auto& m=t.market;
  for(auto* inventory:{&m.goal,&m.wanted,&m.offered,&m.price,&m.postBuy,&m.postSell,&m.household})bag(*inventory);
  m.open=flag();m.automatic=flag();
  m.request.good=Resource(r.byte());m.request.quantity=r.byte();m.request.buy=flag();
  if(!merchandise(m.request.good)||m.request.quantity>Realm::guildCart)throw Error{};
  m.request.partner=int(r.byte())-1;m.request.serial=r.small();m.nextOffer=bounded(r,65536);
  if(m.request.partner>=players||m.nextOffer<1)throw Error{};
  for(auto& lot:m.listings){
    lot.good=Resource(r.byte());lot.serial=r.small();lot.market=id(r);lot.quantity=r.byte();lot.price=r.byte();
    if(!merchandise(lot.good)||lot.quantity>Realm::guildCart||lot.price>25||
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
    if(!civicBuilding(plan.kind))throw Error{};
    plan.site=r.point();
    if(fortification(plan.kind)){
      plan.sections=r.byte();plan.along=r.point();
      if(plan.sections<1||plan.sections>Proposal::maximum||std::abs(plan.along.sq()-1.f)>.0001f)throw Error{};
      if(plan.kind==Kind::Gate&&plan.sections!=1)throw Error{};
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
    f.civic.trust=r.byte();f.civic.levy=count();f.civic.nextCall=bounded(r,tick+Community::day);f.civic.duty=r.byte();
    auto& civic=f.civic;
    civic.taxes=count();civic.waived=count();civic.fines=count();civic.rewards=count();
    civic.refusals=count();civic.served=count();civic.pardoned=count();
    if(civic.trust>100||civic.duty>1||civic.fines>2LL*civic.refusals||
       civic.served+int64_t(civic.pardoned)+civic.duty>civic.refusals)throw Error{};
    f.memory=r.byte();f.hunger=r.byte();f.cold=r.byte();
    for(auto& n:f.grievance){n=r.byte();if(n>100)throw Error{};}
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
  int heldCoins=t.errand.reserved(),heldMeals=0;
  std::vector<int> privateFunds(families),clothFunds(families);
  previous=0;
  for(auto& person:t.adults){
    person.id=id(r);person.family=r.small();
    person.post.duty=Duty(r.byte());
    person.post.spoils=person.post.duty==Duty::Expedition?r.byte():0;
    if(person.post.spoils>WarCouncil::carryLimit||(person.post.spoils&&t.war.stage!=WarStage::Return))throw Error{};
    person.post.site=id(r);
    person.post.until=bounded(r,tick+Community::day);person.nextPay=bounded(r,tick+Community::day);person.unpaidSince=bounded(r,tick);
    if(person.post.duty>=Duty::Count)throw Error{};
    person.job=Job(r.byte());person.choice=Job(r.byte());person.preference=Job(r.byte());issue(person.equipped);
    person.marchOwed=r.byte();
    if(person.marchOwed>WarCouncil::marchPay)throw Error{};
    person.wayfarerUntil=bounded(r,tick+Community::day);
    person.trip={};person.trip.stage=Journey(r.byte());
    if(person.trip.active()){
      person.trip.partner=r.byte();person.trip.site=id(r);person.trip.until=bounded(r,tick+3*Community::day);
      if(person.trip.stage>=Journey::Count||person.trip.partner>=players||!person.trip.site||!person.trip.until)throw Error{};
    }
    person.pocket=count();person.offences=r.small();person.debt=count();person.deadline=bounded(r,tick+3*Community::day);
    auto field=r.byte();
    person.fieldRole=FieldRole(field&15);person.equipping=(field&16)!=0;person.directed=(field&32)!=0;
    if(field>=64||person.fieldRole>=FieldRole::Count||
       (person.equipping&&(!person.directed||
        ((person.fieldRole<FieldRole::Sword||person.fieldRole>FieldRole::Archer)&&
         person.fieldRole!=FieldRole::Club&&person.fieldRole!=FieldRole::Thrower))))throw Error{};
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
      v.buyer=bounded(r,t.nextFamily-1);v.automatic=flag();v.returning=flag();v.individual=flag();
      if(v.individual&&v.action!=Allocation::Buy)throw Error{};
      if(!v.destination||!v.due||(v.reservesRoom()&&!v.house))throw Error{};
      using enum Allocation;
      if((v.action==Neighbour&&!v.buyer)||(v.buyer&&v.action!=Neighbour&&v.action!=Restock)||
        (v.buyer&&(!t.household(v.buyer)||t.families[person.family].id==v.buyer))||
        (v.returning&&v.action!=BuyHome&&v.action!=ProvisionHome&&v.action!=Restock&&v.action!=Neighbour)||
        ((v.action==Restock||v.action==Neighbour)&&!v.automatic)||
        (v.automatic&&v.action!=Restock&&v.action!=Neighbour&&v.action!=Buy&&v.action!=BuyHome&&v.action!=Sell&&v.action!=Deposit))throw Error{};
      if(v.changing()){
        v.slot=people::Slot(r.byte());item(v.garment);
        if(!v.garment.serial||v.slot>=people::Slot::Count)throw Error{};
      }else{
        v.good=Resource(r.byte());v.quantity=r.byte();v.payment=r.small();v.levy=r.small();
        if(v.levy&&(v.levy>v.payment||v.good==Resource::Food||ingredient(v.good)||
           (v.action!=Sell&&v.action!=Neighbour)))throw Error{};
        bool sale=v.action==Buy||v.action==BuyHome||v.action==Sell||v.action==Neighbour;
        if((v.individual||v.action==Borrow||v.action==Repay||v.action==BuyHome||v.action==Discharge)&&
           (!armament(v.good)||v.quantity!=1))throw Error{};
        if(v.action==Restock&&v.buyer&&(v.good!=Resource::Food||v.payment<=v.quantity))throw Error{};
        if((v.action==Restock||v.action==Neighbour)&&v.good!=Resource::Food&&v.good!=Resource::Wood)throw Error{};
        if(!merchandise(v.good)||v.quantity<1||v.quantity>108||v.payment>25*v.quantity||
           (v.action!=Restock&&(v.payment>0)!=sale))throw Error{};
      }
    }
    bag(person.possessions);
    for(auto& piece:person.clothes)item(piece);
    order(person.preferenceOrder);order(person.want);
    person.fitting=bounded(r,t.nextTicket-1);person.budget=count();person.commissionLimit=r.small();
    if(person.commissionLimit&&!person.preferenceOrder.active())throw Error{};
    if(person.possessions[Resource::Gold])throw Error{};
    auto& a=person.agreement;
    a={};a.pact=Pact(r.byte());
    if(a.pact>=Pact::Count)throw Error{};
    if(a.active()){
      a.stage=Delivery(r.byte());a.good=Resource(r.byte());
      a.ticket=bounded(r,t.nextTicket-1);a.begin=bounded(r,tick);a.due=bounded(r,tick+3*Community::day);
      a.quota=r.small();a.progress=r.small();a.coins=r.byte();a.meals=r.byte();a.share=flag();a.price=r.byte();
      if(a.share&&(a.pact!=Pact::Service||a.coins||a.meals||
         (person.job!=Job::Food&&person.job!=Job::Cook&&person.job!=Job::Sow&&person.job!=Job::Fish)))throw Error{};
      a.premium=r.byte();a.conscripted=flag();
      if((a.conscripted&&!t.families[person.family].civic.duty)||a.premium>5||(a.premium&&a.conscripted)||((a.premium||a.conscripted)&&!a.publicWork()))throw Error{};
      a.wood=r.byte();a.ore=r.byte();issue(a.issue);
      if(!a.issue.pieces.empty()&&(!a.training()||a.good!=a.issue.pieces.weapon||
         (person.job!=Job::Watch&&person.job!=Job::Archer)||
         (person.job==Job::Archer)!=(a.good==Resource::Bow)))throw Error{};
      if(person.job==Job::Smith&&a.publicWork()){
        auto recipe=armRecipe(a.good);
        if(!recipe||a.wood!=recipe->wood||a.ore!=recipe->ore)throw Error{};
      }
      a.client=bounded(r,t.nextFamily-1);a.partner=int(r.byte())-1;
      if(production(person.job)){
        auto& c=a.craft;
        bag(c.inputs);c.animal=count();c.wearer=id(r);c.customer=bounded(r,t.nextFamily-1);c.price=r.small();
        order(c.item);
        if(a.publicWork()&&person.job==Job::Cook&&(a.good!=Resource::Food||!mealYield(c.inputs)))throw Error{};
        if(a.publicWork()&&person.job==Job::Sow){
          if(!crop(a.good))throw Error{};
          Inventory seed;
          seed[a.good]=1;
          if(c.inputs!=seed)throw Error{};
        }
        if(c.wearer){
          auto* f=t.household(c.customer);
          if(!f||person.job!=Job::Tailor||!c.item.active()||c.price>512||c.inputs!=recipe(c.item))throw Error{};
          clothFunds[f-t.families.data()]+=c.price;
        }
      }
      if(a.stage>=Delivery::Count||a.good>=Resource::Count||!a.ticket||a.due<a.begin||
         a.partner>=players||a.meals>1||a.wood>6||a.ore>9)throw Error{};
      if(a.pact==Pact::Household){
        auto* f=t.household(a.client);
        if(!f||a.meals||a.coins>16||!a.coins||a.coins!=a.price*a.quota||
          (a.good!=Resource::Food&&a.good!=Resource::Wood))throw Error{};
        privateFunds[f-t.families.data()]+=a.coins;
        continue;
      }
      if(a.client||a.coins>8||(a.coins>0)!=(a.pact==Pact::Wage)||(a.share||a.meals>0)!=(a.pact==Pact::Service)||
         a.wood>6||a.ore>9)throw Error{};
      heldCoins+=a.coins+a.premium;heldMeals+=a.meals;
    }
  }
  for(int i=0;i<families;i++)if(t.families[i].held!=privateFunds[i]||
    t.families[i].clothingHeld!=clothFunds[i])throw Error{};
  for(auto& person:t.adults)if(int buyer=person.agreement.craft.wearer){
    auto* customer=t.find(buyer);
    if(!customer||customer->fitting!=person.agreement.ticket)throw Error{};
  }
  if(office.resident&&!t.find(office.resident))throw Error{};
  if(t.leader.resident&&!t.find(t.leader.resident))throw Error{};
  if(t.errand.active()&&!t.find(t.errand.resident))throw Error{};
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
