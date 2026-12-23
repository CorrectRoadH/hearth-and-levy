#include "view.hpp"
#include "visibility_wire.hpp"
#include "layout.hpp"
#include "rts/hydrology.hpp"
#include "rts/combat_visibility.hpp"
#include <bitset>
#include <cmath>

namespace battle::rts {
using namespace wire;
namespace {
constexpr int ledgerVersion=26;
// Use the same 1/128 m grid as street generation. Relative offsets leave
// room for both ends of a 512 m map, including the exact positive edge.
int gridPoint(float value){return int(std::lround(value*128.f));}
int streetOffset(float value,float origin){
  if(!std::isfinite(value)||std::abs(value)>edge)throw Error{};
  const int offset=32768+gridPoint(value)-gridPoint(origin);
  if(offset<0||offset>65535)throw Error{};
  return offset;
}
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
int angle(float value) { return int(std::lround(std::remainder(value, 2 * pi) * 32767 / pi)) + 32768; }
} // namespace
Writer snapshot(const World &w, const TownView &t, int player) {
  Writer s(Message::View);
  s.byte(ledgerVersion);
  if(w.config.slots[player].hero){
    const auto& h=t.hero;
    s.small(h.resident);
    s.byte(h.outlaw);
    if(h.outlaw){
      player+=players;
      s.small(h.camp);s.small(h.followers);
      s.integer(h.wood);s.integer(h.food);s.integer(h.gold);
      s.byte(int(h.order));s.point(h.destination);
    }
  }
  const auto &side = w.sides[player];
  s.integer(w.tick);
  s.byte(w.winner + 1);
  s.small(side.base);
  s.point(side.capital);
  for (int value : side.stock)
    s.integer(value);
  for (int value : {side.ore, side.population, side.trips, t.foodPrice, t.births, t.adultsGrown, t.enlisted,
                    t.raidTick + 1})
    s.integer(value);
  for(int n:{side.earned,side.raised,side.trained,side.capacity,side.defeated+1})s.integer(n);
  for(int n:side.collected)s.integer(n);
  s.integer(side.slain);
  s.byte(int(side.formation));
  static_assert(techs<=8);
  s.byte(int(side.upgrades));
  s.byte(side.rallied);
  if(side.rallied)s.point(side.rally);
  writeLedger(s,t);
  auto &sight = w.sight[player];
  writeVisibility(s,sight);
  auto emit = [&](int key, bool remains = false) {
    const Object &o = w.objects[key];
    bool own = o.owner == player;
    if ((remains ? !mobile(o.kind) : !o.alive()) || (!own && (o.inside || sight.at(o.p) != 2)))
      return;
    s.small(key);
    s.byte(int(o.kind));
    s.byte(o.owner + 1);
    s.point(o.p);
    s.small(angle(o.angle));
    s.small(o.hp);
    s.small(o.maxHp);
    s.integer(o.built);
    s.small(own||o.owner<0?o.amount:0);
    if(residence(o.kind))s.byte(o.housePlan);
    if(o.kind==Kind::Gate)s.byte(o.gate);
    if(own&&teaches(o.kind)){
      s.byte(int(o.queue.size()));
      for(const auto& item:o.queue){s.byte(int(item.upgrade));s.small(item.remaining);}
    }
    if(o.kind==Kind::Farm){
      s.byte(int(o.field.planted));s.integer(o.field.sown);s.integer(o.field.ready);
      if(own){s.byte(int(o.field.plan));s.small(o.field.sower);s.integer(o.field.harvests);}
    }
    if(building(o.kind)&&!fortification(o.kind)){
      const bool show=seenStreet(o,sight,player);
      static_assert(Object::streetLimit<64&&trafficBands.size()==4);
      s.byte(show?(wearGrade(o)<<6)|int(o.street.size()):0);
      if(show)for(auto p:o.street){
        s.small(streetOffset(p.x,o.p.x));
        s.small(streetOffset(p.z,o.p.z));
      }
    }
    if (!mobile(o.kind))
      return;
    if (remains) {
      s.integer(o.killed);
      s.byte(o.lost);
      s.point(o.impact);
    }
    s.integer(o.appearance);
    s.byte(armBits(o.arms)|(o.levy?128:0));
    const bool throwing=o.swing>=0&&o.loosedStone&&
        (o.arms.weapon==Resource::Pebble||o.arms.weapon==Resource::Count);
    const int count=own?o.stones:int(o.arms.weapon==Resource::Pebble);
    s.byte(count|(o.afloat?64:0)|(throwing?128:0));
    s.small(int(o.stride.phase*65535+.5f));
    s.byte(int(o.stride.amount*255+.5f));s.byte(int(o.stride.run*255+.5f));
    s.byte(int((o.stride.reach-.65f)*500+.5f));
    if(o.kind==Kind::Trader)s.small(angle(o.wheel));
    s.small(own ? o.inside : 0);
    s.byte(int(o.order.task));
    int target = o.order.target;
    if (!w.valid(target) || (w.objects[target].owner != player &&
                             (w.objects[target].inside || sight.at(w.objects[target].p) != 2)))
      target = 0;
    s.small(target);
    // Seeing a rival cart provides no access to its manifest or purse.
    s.byte(own?int(o.cargo):0);
    s.small(own?o.load:0);
    for(auto& style:o.outfit.worn)writeStyle(s,style);
    s.integer(o.swing + 1);
    s.byte(int(o.strike));
    s.byte(o.checked);
    s.integer(o.stagger + 100);
    s.integer(o.parrying + 100);
    s.byte(int(o.stance));
    if(o.controlled()){
      s.integer(o.hurt+999);
      s.integer(o.stanceSince);
      s.byte(o.preparation);
      s.small(angle(o.lookPitch));
      // A driver's contracted destination remains known through fog. No
      // foreign live object, inventory or route is sent.
      if(own&&(o.order.task==Task::Trade||o.order.task==Task::Deposit))s.point(o.order.p);
    }
  };
  for (int key : w.actors)
    emit(key);
  for (int key : w.structures)
    emit(key);
  for (int key : w.sources)
    emit(key);
  for (int key : w.remains)
    emit(key, true);
  s.small(0);
  for(auto& animal:w.sheep){
    bool own=animal.owner==player;
    if(!own&&sight.at(animal.p)!=2)continue;
    s.integer(animal.id);s.byte(animal.owner);s.point(animal.p);
    s.small(angle(animal.facing));s.small(angle(animal.gait));
    s.byte(own?animal.fleece:animal.fleece/25*25);
    s.integer(own?w.tick-animal.born:std::min(Community::day,w.tick-animal.born));
    s.small(own?animal.pen:0);s.small(own?animal.shearer:0);
  }
  s.integer(0);
  for(const auto& boat:w.boats){
    const bool own=boat.owner==player;
    if(!own&&(boat.stage==Sailing::Fitting||sight.at(boat.p)!=2))continue;
    s.byte(1+boat.owner);s.byte(int(boat.stage));s.point(boat.p);s.small(angle(boat.heading));
    s.small((own||boat.afloat())&&w.valid(boat.crew)?boat.crew:0);
    if(own){
      s.small(boat.port);
      s.point(boat.ground);
      s.byte(boat.cargo);
      s.integer(boat.trips);s.integer(boat.landed);
      s.small(boat.stage==Sailing::Fitting?boat.remaining:0);
      s.byte(boat.hold);
    }else s.byte(boat.cargo>0);
  }
  s.byte(0);
  // A client needs the flight path and release time, never the planned damage.
  const CombatVisibility combat{w, player};
  for (auto &m : w.missiles) {
    if (!combat.visible(m))
      continue;
    s.small(m.from);
    s.byte(m.owner);
    s.byte((m.low?2:int(m.tower))|(m.stone?4:0));
    s.integer(m.start);
    s.integer(m.arrive);
    s.point(m.a);
    s.point(clampToMap(m.b));
    s.byte(int(m.draw*drive::drawTicks));
    if(m.draw>0)s.point({m.startHeight,m.endHeight});
  }
  s.small(0);
  for(const auto& a:w.shafts){
    if(!combat.visible(a))continue;
    s.integer(a.tick+1);
    s.small(a.surface);
    s.point(a.p);
    s.point({a.height,a.pitch});
    s.small(angle(a.yaw));
  }
  s.integer(0);
  for (auto &fx : w.effects) {
    if (!combat.visible(fx))
      continue;
    s.byte(1 + int(fx.type));
    s.point(fx.p);
    s.point(fx.dir);
    s.integer(fx.tick);
    s.byte(fx.player);
    s.byte(fx.value);
    s.integer(fx.seed);
  }
  s.byte(0);
  return s;
}
void receiveView(Reader &r, World &w, TownView &t, int player) {
  if (r.type != Message::View||r.byte()!=ledgerVersion||player<0||player>=players)
    throw Error{};
  HeroState hero;
  if(w.config.slots[player].hero){
    hero.resident=id(r);
    const int flag=r.byte();
    if(flag>1)throw Error{};
    if((hero.outlaw=flag!=0)){
      player+=players;
      hero.camp=id(r);hero.followers=r.small();
      hero.wood=bounded(r,1000000000);hero.food=bounded(r,1000000000);hero.gold=bounded(r,1000000000);
      hero.order=HeroOrder(r.byte());hero.destination=r.point();
      if(hero.order<HeroOrder::Follow||hero.order>HeroOrder::Hunt||hero.followers>=maxObjects)throw Error{};
    }
  }
  if(t.hero.outlaw!=hero.outlaw){
    t={};
    w.sight[player%players]={};
    w.sides[player%players]={};
  }
  t.hero=hero;
  auto &side = w.sides[player];
  int tick = bounded(r, 1000000000);
  if (tick < w.tick)
    throw Error{};
  // A slow connection leaves ticks out. Movement runs on across a short gap.
  const int passed = tick - w.tick;
  const bool follows = passed > 0 && passed <= tickRate / 2;
  w.tick = tick;
  w.winner = int(r.byte()) - 1;
  if (w.winner > bandVictory(players-1))
    throw Error{};
  side.base = id(r);
  side.capital = r.point();
  for (auto &value : side.stock)
    value = bounded(r, 1000000000);
  for (int *value : {&side.ore, &side.population, &side.trips, &t.foodPrice, &t.births,
                     &t.adultsGrown, &t.enlisted, &t.raidTick})
    *value = bounded(r, 1000000001);
  --t.raidTick;
  for(auto* n:{&side.earned,&side.raised,&side.trained,&side.capacity,&side.defeated})
    *n=bounded(r,1000000001);
  --side.defeated;
  for(auto& n:side.collected)n=bounded(r,1000000000);
  side.slain=bounded(r,1000000000);
  side.formation=Formation(r.byte());
  if(side.formation>Formation::Loose)throw Error{};
  side.upgrades=r.byte();side.pending=0;
  const int flag=r.byte();
  if(flag>1)throw Error{};
  side.rallied=flag!=0;
  side.rally=flag?r.point():Point{};
  readLedger(r,t,tick,w.config.limit,w.config.skills);
  if((hero.resident&&!t.find(hero.resident))||
     (w.config.slots[player%players].hero&&t.control.resident&&t.control.resident!=hero.resident)||
     (hero.outlaw&&t.adults.size()!=size_t(hero.resident!=0)))throw Error{};
  w.tradePacts.fill(0);
  for(int seat=0;seat<players;++seat){
    auto& link=t.borders[seat];
    if(hero.outlaw&&(link.invited||link.proposed||link.signedPact()))throw Error{};
    if((link.invited||link.proposed)&&(seat==player||!w.config.slots[seat].active()))throw Error{};
    if(link.signedPact()){w.tradePacts[seat]|=1u<<player;w.tradePacts[player]|=1u<<seat;}
  }
  readVisibility(r,w.sight[player]);
  // A campaign can use a remembered store, but cannot reveal an undiscovered
  // one or name a friendly seat. No foreign ledger is needed for these checks.
  auto opponent=[&](int seat){return w.config.slots[seat].active()&&!w.allied(player,seat);};
  if(t.war.rival>=0&&(!opponent(t.war.rival)||
      (w.config.fog&&!w.sight[player].at(t.war.objective))))throw Error{};
  for(int seat=0;seat<players;++seat)
    if((t.war.incoming[seat].tick||t.war.treaties[seat].until)&&!opponent(seat))throw Error{};
  for (auto *list : {&w.actors, &w.structures, &w.sources}) {
    for (int key : *list)
      w.objects[key].hp = 0;
    list->clear();
  }
  w.remains.clear();
  std::bitset<maxObjects> seen;
  for (int key; (key = id(r)) != 0;) {
    if (key >= int(w.objects.size()))
      w.objects.resize(key + 1);
    auto &o = w.objects[key];
    if (seen[key])
      throw Error{};
    seen.set(key);
    // A private doorway is not a visible movement segment. Interpolating
    // from the sleeping position puts the guest eye inside a closed door.
    bool tracked = o.id == key && follows && o.mark == tick - passed && !o.inside &&
                   !(key == t.control.resident && !o.controlled());
    o.id = key;
    o.kind = Kind(r.byte());
    o.owner = int(r.byte()) - 1;
    if (o.kind >= Kind::Count || o.owner >= owners || (bandit(o.owner) && o.kind!=Kind::Worker && o.kind!=Kind::Camp) || (mobile(o.kind) && o.owner < 0))
      throw Error{};
    Point pos = r.point();
    float facing = (r.small() - 32768) * pi / 32767.f;
    o.prev = tracked ? o.p : pos;
    o.lastAngle = tracked ? o.angle : facing;
    o.p = pos;
    o.velocity = (pos - o.prev) * (float(tickRate) / float(std::max(1, passed)));
    o.angle = facing;
    o.mark = tick;
    o.hp = r.small();
    o.maxHp = r.small();
    o.built = bounded(r, 10000000);
    o.amount = r.small();
    o.housePlan=residence(o.kind)?r.byte():0;
    if(o.housePlan>=3)throw Error{};
    if(o.kind==Kind::Gate){
      auto next=r.byte();
      if(next>Object::gateTicks||(!o.complete()&&next))throw Error{};
      o.previousGate=tracked?o.gate:next;
      o.gate=next;
    }
    o.queue.clear();
    if(o.owner==player&&teaches(o.kind)){
      int count=r.byte();
      if(count>techs)throw Error{};
      for(;count>0;--count){
        const auto what=Tech(r.byte());
        const int remaining=r.small();
        if(what>=Tech::Count||remaining<1||remaining>research(what).seconds*tickRate||research(what).site!=o.kind||
           ((side.upgrades|side.pending)&(1u<<int(what))))throw Error{};
        side.pending|=1u<<int(what);
        o.queue.push_back({Kind::Count,what,remaining});
      }
    }
    o.field={};
    if(o.kind==Kind::Farm){
      auto& f=o.field;
      f.planted=Resource(r.byte());f.sown=bounded(r,tick);f.ready=bounded(r,tick+Community::day);
      if(o.owner==player){f.plan=Resource(r.byte());f.sower=id(r);f.harvests=bounded(r,tick);}
      if((f.plan!=Resource::Count&&!crop(f.plan))||(!f.empty()&&!crop(f.planted))||
         (f.empty()&&(f.ready||f.sown||o.amount))||(!f.empty()&&
         (f.ready-f.sown!=tickRate*cropInfo(f.planted).seconds||f.sower))||
         (o.amount&&!f.mature(tick)))throw Error{};
    }
    if(building(o.kind)&&!fortification(o.kind)){
      const int packed=r.byte(),count=packed&63,grade=packed>>6;
      if((!count&&grade)||count==1||count>Object::streetLimit)throw Error{};
      o.traffic=trafficBands[grade];
      o.street.resize(count);
      float metres=0;
      for(int i=0;i<count;++i){
        auto& p=o.street[i];
        p={(gridPoint(o.p.x)+r.small()-32768)/128.f,
           (gridPoint(o.p.z)+r.small()-32768)/128.f};
        if(clampToMap(p)!=p)throw Error{};
        if(i)metres+=distance(p,o.street[i-1]);
        else if(distance(p,o.p)>o.radius()+3.f)throw Error{};
      }
      // Each compressed bend is rounded to 1/128 m on both axes.
      if(metres>maxStreetMetres+.25f||(count&&!seenStreet(o,w.sight[player],player)))throw Error{};
    }
    if (!o.maxHp || o.hp > o.maxHp || (!o.hp && !mobile(o.kind)))
      throw Error{};
    if (mobile(o.kind)) {
      if (!o.hp) {
        o.killed = bounded(r, tick);
        o.lost = r.byte();
        o.impact = r.point();
        if (o.lost != 0 && o.lost != 4 && o.lost != 7 && o.lost != 10 && o.lost != 12)
          throw Error{};
      }
      o.appearance=r.integer();
      const int bits=r.byte();
      o.levy=(bits&128)!=0;
      o.arms=readArms(bits&127);
      const int ammo=r.byte();
      o.stones=uint8_t(ammo&63);
      o.afloat=(ammo&64)!=0;
      o.loosedStone=(ammo&128)!=0;
      if(o.stones>stonePouch||(o.arms.weapon==Resource::Pebble)!=bool(o.stones)||
         (o.owner!=player&&o.stones>1))throw Error{};
      if(o.levy&&o.kind!=Kind::Worker)throw Error{};
      for(auto g:militaryGoods)
        if(o.arms.has(g)&&!canEquip(people::bodyFor(w.personSeed(key)),g))throw Error{};
      o.lastStride=o.stride;
      o.stride={r.small()/65535.f,r.byte()/255.f,r.byte()/255.f,.65f+r.byte()/500.f};
      if(!tracked)o.lastStride=o.stride;
      if(o.kind==Kind::Trader)o.wheel=(int(r.small())-32768)*pi/32767.f;
      o.inside = id(r);
      o.order.task = Task(r.byte());
      o.order.target = id(r);
      o.cargo = Resource(r.byte());
      o.load = r.small();
      for(auto& style:o.outfit.worn)style=readStyle(r);
      if(o.kind!=Kind::Ram&&!o.outfit.fits(people::bodyFor(w.personSeed(key))))throw Error{};
      o.swing = bounded(r, tick + 1) - 1;
      if(o.loosedStone&&(o.swing<0||(o.arms.weapon!=Resource::Pebble&&o.arms.weapon!=Resource::Count)))throw Error{};
      o.strike = Strike(r.byte());
      o.checked = r.byte() != 0;
      o.stagger = bounded(r, tick + 100) - 100;
      o.parrying = bounded(r, tick + 200) - 100;
      o.stance=Stance(r.byte());
      o.stanceSince=0;
      o.preparation=0;
      o.lookPitch=0;
      if(o.stance>=Stance::Count)throw Error{};
      if(o.controlled()){
        o.hurt=bounded(r,tick+999)-999;
        o.stanceSince=bounded(r,tick);
        o.preparation=r.byte();
        if(o.preparation>(o.bow()?drive::drawTicks:drive::heavyTicks))throw Error{};
        o.lookPitch=(int(r.small())-32768)*pi/32767.f;
        if(std::abs(o.lookPitch)>drive::pitchLimit+.001f)throw Error{};
        if(o.owner==player&&(o.order.task==Task::Trade||o.order.task==Task::Deposit))o.order.p=r.point();
      }
      if(o.owner==player&&o.controlled()!=(t.control.resident==key))throw Error{};
      if (o.order.task > Task::Sow || o.cargo >= Resource::Count || o.strike > Strike::overhead)
        throw Error{};
      if (o.hp)
        w.actors.push_back(key);
      else
        w.remains.push_back(key);
    } else if (building(o.kind))
      w.structures.push_back(key);
    else
      w.sources.push_back(key);
  }
  if(hero.camp&&(!w.valid(hero.camp)||w.objects[hero.camp].owner!=player||
                 w.objects[hero.camp].kind!=Kind::Camp))throw Error{};
  for(auto& home:t.homes){
    auto* owner=t.household(home.family);
    if(!w.valid(home.house)||w.objects[home.house].owner!=player||!residence(w.objects[home.house].kind)||
        !w.objects[home.house].complete()||home.used()+t.reservedSpace(home.house)>chestLimit(w.objects[home.house].kind)||
        (home.family&&(!owner||owner->house!=home.house)))throw Error{};
  }
  for(auto& f:t.families)if(f.house){
    auto* h=t.chest(f.house);
    if(!h||h->family!=f.id)throw Error{};
  }
  int party=0,carried=0;
  for(auto& person:t.adults){
    if(!w.valid(person.id)||w.objects[person.id].owner!=player||!mobile(w.objects[person.id].kind))
      throw Error{};
    if(person.post.duty==Duty::Expedition){
      const auto& unit=w.objects[person.id];
      const bool volunteer=t.war.reason==Resource::Food&&unit.kind==Kind::Worker&&unit.levy&&
          person.fieldRole==FieldRole::Levy&&!person.directed&&!person.equipping&&!person.equipped.borrowed&&
          person.equipped.ownsWeapon()&&!person.agreement.active()&&!person.visit.active()&&!person.trip.active();
      if((!military(unit.kind)&&!volunteer)||unit.controlled())throw Error{};
      ++party;
      carried+=person.post.spoils;
    }
  }
  if(t.war.away!=party||t.war.carried!=carried)throw Error{};
  for(auto& person:t.adults){
    auto fit=people::bodyFor(w.personSeed(person.id));
    if(person.trip.active()&&(person.trip.partner==player||person.directed||person.visit.active()||
       person.agreement.active()||!w.config.slots[person.trip.partner].active()))throw Error{};
    if(!jobAllowed(person.job,w.personSeed(person.id))||!jobAllowed(person.choice,w.personSeed(person.id))||
       person.equipped.pieces!=w.objects[person.id].arms||
       (!people::canWearArmour(fit)&&(person.agreement.training()||military(w.objects[person.id].kind))))throw Error{};
    for(int i=0;i<people::garmentCount;i++){
      auto& piece=person.clothes[i];
      if(!piece.serial||!piece.style.fits(fit)||piece.style!=w.objects[person.id].outfit.worn[i])throw Error{};
    }
    for(auto& order:{person.preferenceOrder,person.want})if(order.active()&&!order.style.fits(fit))throw Error{};
    auto& v=person.visit;
    if(v.active()&&(!w.valid(v.destination)||w.objects[v.destination].owner!=player||
       t.families[person.family].house!=v.house||!building(w.objects[v.destination].kind)||
       (v.changing()&&!v.garment.style.fits(fit))||
       (v.insideSince>=0&&w.objects[person.id].inside!=v.destination)))throw Error{};
    if(person.deliverySince>=0&&(!w.objects[person.id].inside||!person.agreement.active()||
       person.agreement.stage!=Delivery::Returning))throw Error{};
    auto& craft=person.agreement.craft;
    if(craft.wearer&&(!t.find(craft.wearer)||!craft.item.style.fits(people::bodyFor(w.personSeed(craft.wearer)))))throw Error{};
  }
  std::vector<Sheep> next;
  next.reserve(w.sheep.size());
  for(int key;(key=bounded(r,1000000000))!=0;){
    if(next.size()>=256||(!next.empty()&&next.back().id>=key))throw Error{};
    auto& animal=next.emplace_back();
    animal.id=key;animal.owner=r.byte();
    animal.p=r.point();animal.prev=animal.p;
    auto prior=std::ranges::lower_bound(w.sheep,key,{},&Sheep::id);
    animal.facing=(r.small()-32768)*pi/32767.f;
    animal.gait=(r.small()-32768)*pi/32767.f;
    animal.previousFacing=animal.facing;
    animal.previousGait=animal.gait;
    if(prior!=w.sheep.end()&&prior->id==key){
      animal.prev=prior->p;
      animal.previousFacing=prior->facing;
      animal.previousGait=prior->gait;
      animal.moving=prior->moving;
      animal.blend();
    }
    animal.fleece=r.byte();animal.born=tick-bounded(r,tick+3*Community::day);
    animal.pen=id(r);animal.shearer=id(r);
    if(animal.owner>=players||animal.fleece>100)throw Error{};
  }
  w.sheep.swap(next);
  std::vector<Skiff> boats;
  std::bitset<maxObjects> rowers;
  std::array<int,players> entries{};
  for(int owner;(owner=int(r.byte())-1)>=0;){
    if(owner>=players||++entries[owner]>Skiff::perTown||w.config.map!=Map::Estuary)throw Error{};
    auto& craft=boats.emplace_back();
    craft.stage=Sailing(r.byte());craft.owner=owner;craft.p=craft.prev=r.point();
    craft.heading=craft.lastHeading=(r.small()-32768)*pi/32767.f;
    craft.crew=id(r);
    if(craft.stage>=Sailing::Count)throw Error{};
    if(owner==player){
      craft.port=id(r);
      craft.ground=r.point();
      craft.cargo=r.byte();
      craft.trips=bounded(r,1000000000);craft.landed=bounded(r,1000000000);
      craft.remaining=r.small();
      auto held=r.byte();
      if(!craft.port||held>1||craft.remaining>Skiff::fitting||craft.cargo>Skiff::capacity||
         (!craft.afloat()&&craft.cargo)||
         (!w.valid(craft.port)&&craft.stage!=Sailing::Inward)||
         (w.valid(craft.port)&&(w.objects[craft.port].kind!=Kind::Wharf||
          (w.objects[craft.port].owner!=player&&craft.stage!=Sailing::Inward))))throw Error{};
      craft.hold=held!=0;
      if(craft.crew&&!t.find(craft.crew))throw Error{};
    }else{
      craft.cargo=r.byte();
      if(craft.cargo>1||craft.stage==Sailing::Fitting||w.sight[player].at(craft.p)!=2||
         (!craft.afloat()&&craft.crew))throw Error{};
    }
    if(craft.afloat()){
      if(!w.valid(craft.crew)||rowers[craft.crew])throw Error{};
      const auto& rower=w.objects[craft.crew];
      if(!rower.afloat||rower.kind!=Kind::Worker||rower.owner!=owner||rower.inside||distance(rower.p,craft.p)>.1f)throw Error{};
      rowers.set(craft.crew);
    }
    for(auto& old:w.boats)if(old.owner==owner&&(craft.port?old.port==craft.port:old.crew==craft.crew)&&
        distance(old.p,craft.p)<3.f){
      craft.prev=old.p;craft.lastHeading=old.heading;
      break;
    }
  }
  for(int key:w.actors)if(w.objects[key].afloat!=rowers[key])throw Error{};
  w.boats.swap(boats);
  w.missiles.clear();
  for (int from; (from = id(r)) != 0;) {
    Missile m{};
    m.from = from;
    m.owner = r.byte();
    const auto path = r.byte();
    if (path > 2 && path != 4)
      throw Error{};
    m.stone=path==4;
    m.tower = path == 1;
    m.low = path == 2;
    m.start = bounded(r, tick);
    m.arrive = bounded(r, tick + tickRate * 10);
    m.a = r.point();
    m.b = r.point();
    m.draw=float(r.byte())/drive::drawTicks;
    if(m.draw>1||(m.draw>0&&path!=0&&path!=4))throw Error{};
    if(m.draw>0){
      auto heights=r.point();
      m.startHeight=heights.x;
      m.endHeight=heights.z;
    }
    if (m.owner >= owners || m.arrive <= tick)
      throw Error{};
    w.missiles.push_back(m);
  }
  w.shafts.clear();
  while(auto placed=bounded(r,tick+1)){
    EmbeddedArrow a{};
    a.tick=placed-1;
    a.surface=id(r);
    a.p=r.point();
    auto values=r.point();
    a.height=values.x;
    a.pitch=values.z;
    a.yaw=(int(r.small())-32768)*pi/32767.f;
    if(tick-a.tick>EmbeddedArrow::life||std::abs(a.pitch)>pi*.5f+.001f||
       (a.surface&&(!w.valid(a.surface)||(w.objects[a.surface].kind!=Kind::Range&&
           !fortification(w.objects[a.surface].kind))))||w.shafts.size()>=EmbeddedArrow::limit)throw Error{};
    w.shafts.push_back(a);
  }
  w.effects.clear();
  for (int type; (type = r.byte()) != 0;) {
    if (type > 1 + int(Effect::Parry))
      throw Error{};
    Effect fx{};
    fx.type = Effect::Type(type - 1);
    fx.p = r.point();
    fx.dir = r.point();
    fx.tick = bounded(r, tick);
    fx.player = r.byte();
    fx.value = r.byte();
    fx.seed = r.integer();
    if (fx.player >= owners)
      throw Error{};
    w.effects.push_back(fx);
  }
  r.finish();
}

bool receiveViewFrame(Reader &r, Bytes &pending, World &w, TownView &t, int player) {
  if (r.type == Message::View) {
    if (!pending.empty())
      throw Error{};
    receiveView(r, w, t, player);
    return true;
  }
  if (r.type != Message::Fragment)
    throw Error{};
  int final = r.byte();
  auto bytes = r.remaining();
  if (final > 1 || bytes.empty() || bytes.size() > fragmentPayload || pending.size() + bytes.size() > viewLimit)
    throw Error{};
  pending.insert(pending.end(),bytes.begin(),bytes.end());
  if (!final)
    return false;
  Reader whole(pending);
  receiveView(whole, w, t, player);
  pending.clear();
  return true;
}
} // namespace battle::rts
