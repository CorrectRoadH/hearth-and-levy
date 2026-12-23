#include "play/counter.hpp"
#include "play/hand_prompt.hpp"
#include "play/first_person.hpp"
#include "town_fixture.hpp"

using namespace battle;
using namespace battle::rts;
#include "rts/homes.hpp"

using namespace town_test;
namespace {
struct Hands : Game {
  float yaw = 0;
  void begin() {
    step();
    send({Verb::Possess, 0, id});
  }
  void input(int mask = 0, int ticks = 1) {
    while (ticks--) {
      send({Verb::Direct, mask, id, {yaw, -.21f}});
      step();
    }
  }
  void place(Point at, float angle = 0) {
    yaw = angle;
    u.p = u.prev = u.anchor = at;
    u.angle = u.lastAngle = yaw;
    u.doorway = 0;
    u.velocity = {};
    w.rebuild();
    input();
  }
  void face(int site) {
    const auto &b = w.objects[site];
    if (residence(b.kind) && b.complete())
      place(homeDoor(b, w.config.slots[0].faction) + drive::forward(b.angle) * 1.42f, wrap(b.angle + pi));
    else
      place(b.p + Point{0, -b.radius() - .81f});
    check(focus().site == site, "expected work site");
  }
  Interaction focus(float preview = 0) const { return focusAt(w, u, yaw, -.21f, preview); }
  HandPrompt prompt() const { return handPrompt(w, t, u, focus(3)); }
  Command action(char key, int index = 0) {
    int site = counterAt(w, t, u, yaw, -.21f);
    check(site != 0, "counter available");
    auto options = counterPage(w, t, u, site, index);
    const auto *cmd = options.order(key);
    if (!cmd)
      std::fprintf(stderr, "missing key %c in %s %s\n", key, options.title.c_str(), options.detail.c_str());
    check(cmd != nullptr, "counter offers action");
    wire::Writer packet(wire::Message::Order);
    packet.command(*cmd);
    wire::Reader read(packet.data);
    auto order = read.command();
    read.finish();
    check(order.ids == cmd->ids && order.target == cmd->target && order.value == cmd->value &&
              order.rate == cmd->rate && order.serial == cmd->serial && order.style == cmd->style,
          "counter request survives serialization");
    return order;
  }
  void mirror() {
    auto msg = snapshot(w, t, 0);
    World copy(config(), [](World &v) { v.managed = true; });
    TownView ledger;
    wire::Reader read(msg.data);
    receiveView(read, copy, ledger, 0);
    const auto &who = copy.objects[id];
    check(ledger.control == t.control && who.order.task == u.order.task && who.stance == u.stance,
          "public station and private feedback");
    const auto &remote = *ledger.find(id);
    check(remote.possessions == r().possessions && remote.agreement.progress == r().agreement.progress,
          "owner sees contract and bag");
    check(focusAt(copy, who, yaw, -.21f).site == focus().site, "guest and host agree on the work site");
  }
};
void forgeAndTrain() {
  Hands g;
  auto forge = g.spawn(Forge, {0, -9});
  auto range = g.spawn(Range, {-9, -6});
  g.begin();
  g.face(forge);
  check(g.prompt().caption.find("4 ore") != std::string::npos, "missing materials explained");
  g.input(drive::Use, 4);
  check(!g.r().agreement.active() && g.t.control.result == Result::Unavailable, "no free smithing");
  g.side.ore = 4;
  int wood = g.side.stock[1];
  g.input();
  g.input(drive::Use, 9);
  check(g.r().job == Job::Smith && g.r().agreement.progress == 9 && g.u.stance == Stance::Work,
        "station work once per tick");
  check(!g.side.ore && g.side.stock[1] == wood - 2 && g.prompt().progress > 0, "real escrow and progress");
  g.mirror();
  g.input();
  check(!g.r().agreement.active() && g.side.ore == 4 && g.side.stock[1] == wood && !g.t.armoury[Resource::Sword],
        "interrupted shift refunded");
  g.input(drive::Use, 4);
  g.step(drive::stale + 1);
  check(!g.r().agreement.active() && g.side.ore == 4 && g.side.stock[1] == wood,
        "stale input cancels an open shift");
  g.input(drive::Use, 6);
  g.yaw = pi;
  g.input(drive::Use, 1);
  check(!g.r().agreement.active() && g.side.ore == 4, "looking away interrupted a shift");
  g.yaw = 0;
  g.input();
  g.input(drive::Use, 6 * tickRate);
  check(!g.side.ore && g.t.armoury[Resource::Sword] == 1 && g.logged(Entry::Forged) && g.u.stance == Stance::Ready,
        "smithing produces a sword");
  g.input(drive::Use, 4);
  check(g.t.armoury[Resource::Sword] == 1 && g.t.control.result == Result::Completed, "held completion never repeats");
  g.face(range);
  g.input();
  g.input(drive::Use,2);
  check(!g.r().agreement.active()&&g.t.armoury[Resource::Sword]==1,"archer used the wrong weapon");
  g.input();
  g.face(forge);
  g.send({Verb::Reserve,int(Resource::Bow),2});
  g.input(drive::Use,6*tickRate);
  check(g.t.armoury[Resource::Bow]==1&&g.side.stock[1]==wood-8,"bow arrived without timber");
  g.input();
  g.face(range);
  g.input(drive::Use, 9);
  check(g.r().agreement.training() && !g.t.armoury[Resource::Bow], "training reserves a real bow");
  g.input(drive::Forward);
  check(g.t.armoury[Resource::Bow] == 1 && !g.r().agreement.active(), "leaving training restores bow");
  g.input();
  g.input(drive::Use, 6 * tickRate);
  check(g.u.kind == Bowman && !g.t.armoury[Resource::Bow] && g.t.armoury[Resource::Sword]==1 && g.u.arms.weapon==Resource::Bow && g.side.stock[1] == wood - 8 && g.u.controlled(),
        "resident trained in place");
  g.input();
  g.face(forge);
  g.input(drive::Use, 2);
  check(!g.r().agreement.active() && g.u.kind == Bowman, "active watch cannot take a second job");
  g.face(range);
  auto standDown = g.action('Q');
  g.send(standDown);
  check(g.u.kind == Worker && g.t.armoury[Resource::Bow] == 1 && g.logged(Entry::Returned) && g.u.controlled(),
        "stand down and return issued bow");
  check(!g.host.request(0, standDown).empty() && g.t.armoury[Resource::Bow] == 1, "duplicated returned bow");
}

void atCounters() {
  Hands g;
  const int market = g.spawn(Market, {0, -9});
  g.step(2 * tickRate);
  g.begin();
  int home = g.family().house;
  check(home, "test household has a door");
  g.face(g.side.base);
  auto grant = g.action('E');
  const auto good = Resource::Food;
  int stock = g.side.stock[0], bag = g.r().possessions[good];
  auto deny = [&](const Command &c) { check(!g.host.request(0, c).empty(), "invalid transfer must fail"); };
  auto extra = grant;
  extra.rate = 2;
  deny(extra);
  extra = grant;
  extra.ids[2] = market;
  deny(extra);
  check(!g.host.request(1, grant).empty(), "opposing player cannot take stock");
  g.send(grant);
  deny(grant);
  g.mirror();
  check(g.side.stock[0] == stock - 1 && g.r().possessions[good] == bag + 1 && !g.r().visit.active(),
        "counter grant once");
  check(g.u.controlled() && g.u.stance == Stance::Ready, "counter preserved possession");
  g.input(0, 4);
  g.face(home);
  deny(grant);
  auto put = g.action('E');
  g.send(put);
  check(g.t.chest(home)->stock[good] == 1 && g.r().possessions[good] == bag, "chest deposit");
  g.input(0, 4);
  auto take = g.action('F');
  g.send(take);
  check(!g.t.chest(home)->stock[good] && g.r().possessions[good] == bag + 1, "chest withdrawal");
  g.input(0, 4);
  g.send(put);
  g.input(0, 4);
  int meals = g.family().pantry;
  g.send(g.action('Q'));
  check(g.family().pantry == meals + 1 && !g.t.chest(home)->stock[good], "stock pantry");
  g.input(0, 4);
  g.face(market);
  auto buy = g.action('E');
  const auto cost = g.t.market.price[good];
  int coins = g.family().coins;
  g.send(buy);
  check(g.family().coins == coins - cost && g.r().possessions[good] == bag + 1,
        "paid with household money");
  g.input(0, 4);
  g.send({Verb::Reserve, int(good), g.side.stock[0] + 8});
  g.input();
  const auto sale = g.t.market.price[good];
  g.send(g.action('F'));
  check(g.family().coins == coins - cost + sale && g.r().possessions[good] == bag, "market sale");
  g.input(0, 4);
  g.yaw = pi;
  g.input();
  deny(buy);
  g.face(market);
  g.step(drive::stale + 1);
  deny(buy);
  g.input();
  g.send({Verb::Relinquish, 0, g.id});
  deny(buy);
  g.step();
  check(!g.r().visit.active(), "late direct action cannot become routed order");
}

void workSites() {
  Hands g;
  auto site = g.w.spawn(House, 0, g.side.capital + Point{0, -9}, false);
  auto gate = g.spawn(Gate, {-12, -6});
  auto field = g.spawn(Farm, {8, -10});
  g.begin();
  const auto p = g.w.objects[site].p;
  g.place(p + Point{0, -g.w.objects[site].radius() - 3});
  check(!g.focus().site && g.focus(3).site == site && !g.focus(3).ready(),
        "preview is further than arm reach");
  g.input(drive::Use, 10);
  check(!g.w.objects[site].built && !g.r().agreement.active(), "distant use does not spend labour");
  g.face(site);
  g.send(g.action('E'));
  check(g.t.bonus[int(Job::Build)] == 1, "paid project incentives");
  g.input(drive::Use, 1 + tickRate * spec(House).seconds);
  check(g.w.objects[site].complete() && !g.r().agreement.active() && g.logged(Entry::Built),
        "finish construction across shifts");
  g.face(gate);
  g.send(g.action('E'));
  g.send(g.action('Q'));
  check(g.t.watch.guards == 1 && g.t.watch.focus == gate, "guard order targets a real gate");
  g.place(g.w.objects[field].p + Point{0, -.73f});
  g.send(g.action('E', 2));
  check(g.w.objects[field].field.plan == Resource::Peas, "future crop order");
  int seeds = g.t.granary[Resource::Peas];
  g.input(drive::Use, 12);
  check(g.t.granary[Resource::Peas] == seeds - 1 && g.r().job == Job::Sow, "sowing paid from granary");
  g.input();
  check(g.t.granary[Resource::Peas] == seeds && g.w.objects[field].field.empty(),
        "cancelled sowing restores seed");
  g.input(drive::Use, tickRate * 5);
  check(g.w.objects[field].field.planted == Resource::Peas && g.t.sowings == 1, "single rotation planted");
  g.input(0, tickRate * 23);
  g.input(drive::Use, 18);
  g.input();
  check(g.u.load > 0 && g.u.cargo == Resource::Peas && g.u.order.task == Task::Deposit,
        "harvest carried to store");
  int load = g.u.load;
  g.face(g.u.order.target);
  g.input(drive::Use);
  check(!g.u.load && g.t.granary[Resource::Peas] == seeds - 1 + load, "actual crop deposit");
  g.input();
  g.face(g.side.base);
  int meals = g.t.mealsCooked;
  g.input(drive::Use, 6 * tickRate);
  check(g.t.mealsCooked > meals && g.logged(Entry::Cooked), "turn crops into meals at town hall");
}

void shearOne() {
  Hands g;
  int pen = g.spawn(Pasture, {1, -9});
  int loom = g.spawn(Weaver, {6, -12});
  int shop = g.spawn(Tailor, {-11, 11});
  int buyer = g.t.adults[2].id;
  g.step(tickRate);
  const auto &household = g.t.families[g.t.find(buyer)->family];
  Command noShopping{Verb::Household, int(HouseRule::Trade), int(Shopping::Closed), {}, {household.house}};
  noShopping.serial = household.id;
  g.send(noShopping);
  g.spawn(Market, {0, -17});
  g.step(tickRate * 24);
  const auto fit = people::bodyFor(g.w.personSeed(buyer));
  people::Style shirt{people::Quality::Plain, people::Pattern::Solid, people::Dye::Flax, 1, fit};
  g.send({Verb::Commission, int(people::Slot::Shirt), 0, {}, {buyer}, false, 0, shirt});
  g.begin();
  const Sheep *chosen = nullptr;
  for (auto &s : g.w.sheep) {
    if (s.pen != pen || s.shearer || s.yard != Sheep::Yard::Graze)
      continue;
    g.place(s.p + Point{0, -.77f});
    if (g.focus().animal == s.id) {
      chosen = &s;
      break;
    }
  }
  check(chosen != nullptr, "can select an individual sheep");
  int id = chosen->id;
  g.input(drive::Use, 12);
  check(g.r().agreement.craft.animal == id && chosen->shearer == g.id, "locks selected sheep");
  g.mirror();
  g.input();
  check(!chosen->shearer && chosen->fleece == 100 && g.u.load == 0, "release restores fleece");
  g.input(drive::Use, tickRate * 4);
  check(g.u.load == 4 && g.u.cargo == Resource::Wool && !chosen->shearer && chosen->fleece < 100,
        "four wool on shearer");
  check(std::ranges::count_if(g.w.sheep, [=](const auto &s) { return s.pen == pen && s.fleece < 100; }) ==
            1,
        "only chosen fleece shorn");
  check(g.t.textiles.stock[Resource::Wool] == 0, "no credit before delivery");
  g.face(g.u.order.target);
  g.input(drive::Use);
  check(g.t.textiles.stock[Resource::Wool] == 4 && !g.u.load, "actual delivery credits wool");
  g.face(loom);
  g.input(drive::Use, tickRate * 7);
  check(g.t.textiles.stock[Resource::Wool] == 1 && g.t.textiles.stock[Resource::Cloth] == 2,
        "weaving consumes the fleece delivery");
  for (int n = 0; n < 45 * tickRate && g.t.find(buyer)->visit.active(); ++n)
    g.input();
  check(!g.t.find(buyer)->visit.active(), "customer finished the market trip before fitting");
  g.face(shop);
  g.input(drive::Use, 10);
  check(g.t.find(buyer)->fitting && !g.t.textiles.stock[Resource::Cloth], "tailor reserves paid fitting");
  g.input();
  check(!g.t.find(buyer)->fitting && g.t.textiles.stock[Resource::Cloth] == 2,
        "cancelled fitting returns cloth");
  g.input(drive::Use, tickRate * 7);
  check(g.t.textiles.made == 1 && !g.t.textiles.stock[Resource::Cloth], "tailor fills order");
  int tannery = g.spawn(Tannery, {-10, -7});
  g.face(tannery);
  g.input(drive::Use, tickRate * 7);
  check(g.t.textiles.stock[Resource::Leather] > 0 && g.t.textiles.stock[Resource::Hide] == 1,
        "controlled tannery shift");
  g.send({Verb::Relinquish, 0, g.id});
  g.until([&] { return !g.t.find(buyer)->visit.active(); }, 55);
  const auto &customer = *g.t.find(buyer);
  check(customer.clothes[1].maker == g.id && customer.clothes[1].style == shirt,
        "customer wore actual shirt");
  const auto &f = g.t.families[customer.family];
  g.send({Verb::Possess, 0, buyer});
  auto &actor = g.w.objects[buyer];
  const auto &home = g.w.objects[f.house];
  const float yaw = wrap(home.angle + pi);
  actor.prev = actor.p = homeDoor(home, g.w.config.slots[0].faction) + drive::forward(home.angle) * 1.42f;
  g.w.rebuild();
  g.send({Verb::Direct, 0, buyer, {yaw, -.12f}});
  g.step();
  auto options = counterPage(g.w, g.t, actor, f.house, -1);
  auto wear = options.order('E');
  check(wear && wear->verb == Verb::SwapGarment, "home wardrobe lists a real spare");
  auto old = *wear;
  old.serial += 5;
  check(!g.host.request(0, old).empty(), "stale garment rejected");
  g.send(*wear);
  check(customer.clothes[1].serial == wear->serial &&
            actor.outfit[people::Slot::Shirt] == customer.clothes[1].style,
        "home wardrobe updates the visible outfit");
}

void sowerHandover() {
  for (bool finish : {false, true}) {
    Hands g;
    const int plot = g.spawn(Farm, {1, -8});
    g.set(Job::Sow);
    g.until([&] { return g.r().job == Job::Sow && g.r().agreement.progress > 3; });
    const auto ticket = g.r().agreement.ticket;
    const auto grain = g.r().agreement.good;
    int seeds = g.t.granary[grain];
    g.begin();
    const auto progress = g.r().agreement.progress;
    g.input(0, 18);
    check(g.w.objects[plot].field.sower == g.id && g.r().agreement.ticket == ticket &&
              g.r().agreement.progress == progress,
          "takeover preserves reserved seed and freezes labour");
    check(g.prompt().caption.find("Resume") != std::string::npos, "resume prompt");
    if (finish) {
      g.input(drive::Use, 5 * tickRate);
      check(g.t.sowings == 1 && g.w.objects[plot].field.planted == grain && g.t.granary[grain] == seeds,
            "resume with original ticket and one seed");
    } else {
      g.input(drive::Forward);
      check(!g.r().agreement.active() && !g.w.objects[plot].field.sower && g.t.granary[grain] == seeds + 1,
            "walking away frees the plot and seed");
    }
  }
}
void unavailable() {
  Hands g;
  int plot = g.spawn(Farm, {1, -8});
  g.begin();
  auto atField = [&]() { g.place(g.w.objects[plot].p); };
  atField();
  g.w.objects[plot].field.sower = g.t.adults[1].id;
  check(g.prompt().caption.find("Another") != std::string::npos, "occupied seed row explained");
  g.input(drive::Use, 5);
  check(!g.r().agreement.active(), "occupied row cannot be stolen");
  g.input();
  g.w.objects[plot].field.sower = 0;
  g.send({Verb::CropPlan, int(Resource::Peas), plot});
  g.face(g.side.base);
  while (g.t.granary[Resource::Peas]) {
    g.send(g.action('E', int(std::ranges::find(goods, Resource::Peas) - std::begin(goods))));
    g.input(0, 4);
  }
  atField();
  check(g.prompt().caption.find("seed") != std::string::npos, "depleted seed type explained");
  g.input(drive::Use, 5);
  check(!g.r().agreement.active(), "cannot sow without seed");
  g.input();
  g.send({Verb::CropPlan, int(Resource::Wheat), plot});
  g.send({Verb::Charter, int(Charter::Wages)});
  g.side.stock[3] = 0;
  g.purse = coins(g.w, g.host);
  check(g.prompt().caption.find("funds") != std::string::npos, "unfunded row explained");
  g.input(drive::Use, 3);
  check(!g.r().agreement.active(), "unfunded shift cannot start");
}

void kitchenReserve() {
  Hands g;
  const auto market = g.spawn(Market, {0, -9});
  g.step(tickRate);
  g.begin();
  g.face(market);
  check(g.prompt().caption.find("freight") != std::string::npos, "no automatic load advertised");
  const auto grain = Resource::Peas;
  const auto price = g.t.counter.lines[int(grain)].buyPrice;
  check(price > 0, "farm seed quote");
  g.send(counterOrder(g.t, g.r(), market, CounterAction::Import, int(grain), 1, price));
  g.face(g.u.order.target);
  g.input(drive::Use);
  g.face(g.side.base);
  g.input(drive::Use);
  g.input();
  check(g.t.granary[grain] == 5 && g.t.counter.crop == grain && g.t.counter.timber,
        "ordinary kitchen quote");
  g.side.stock[1] = 1;
  g.send({Verb::Plan, int(Farm), 0, g.side.capital + Point{6, -7}});
  g.input();
  check(!g.t.counter.timber && g.t.counter.crop == Resource::Count &&
            !g.prompt().caption.starts_with("Hold [E]"),
        "kitchen protected the timber needed for the planned field");
  g.input(drive::Use);
  check(!g.r().agreement.active() && g.t.granary[grain] == 5 && g.side.stock[1] == 1,
        "blocked cook spent reserves");
  g.send({Verb::CancelPlan});
  g.input();
  const auto quoted = g.t.counter;
  check(quoted.timber && quoted.crop == grain && g.prompt().caption.find("6 meals") != std::string::npos,
        "released timber updated meal quote");
  g.input(drive::Use);
  check(g.r().agreement.craft.inputs[quoted.crop] == 4 && g.r().agreement.craft.inputs[Resource::Wood] == 1,
        "kitchen quote differed from reservation");
  g.mirror();
  g.input();
  check(g.side.stock[1] == 1 && g.t.granary[grain] == 5,
        "cancelled kitchen shift returned batch and timber");
}

void freight() {
  Hands g;
  const int market = g.spawn(Market, {0, -9});
  const int depot = g.spawn(Depot, {11, 12});
  const int other = g.w.spawn(Depot, 1, g.side.capital + Point{0, -17});
  g.step(tickRate);
  g.begin();
  g.face(market);
  constexpr int count = int(std::size(goods));
  const auto page = counterPage(g.w, g.t, g.u, market, 1);
  check(page.jump('Q') == count + 1 && !page.order('Q'), "freight tab is local navigation");
  const auto sale = g.action('F', page.jump('Q'));
  check(sale.verb == Verb::Counter && sale.value == int(CounterAction::Export) &&
            sale.target == int(Resource::Wood),
        "export item");
  const auto stock = g.side.stock[1], cash = g.side.stock[3];
  auto reject = [&](Command c) { check(!g.host.request(0, c).empty(), "invalid freight accepted"); };
  auto bad = sale;
  bad.ids[1] = 0;
  reject(bad);
  bad = sale;
  bad.rate = 19;
  reject(bad);
  bad = sale;
  bad.serial++;
  reject(bad);
  bad = sale;
  bad.value = int(CounterAction::Count);
  reject(bad);
  bad = sale;
  bad.target = int(Resource::Gold);
  reject(bad);
  bad = sale;
  bad.target = int(Resource::Food) + 256;
  reject(bad);
  const int full = g.side.stock[0];
  g.side.stock[0] = 9;
  g.send({Verb::Sell, int(Resource::Food), 9, {}, {market}});
  g.input();
  check(!g.t.counter.quantity, "carrier's own ration was quoted for export");
  g.input(drive::Use);
  check(!g.r().agreement.active() && !g.u.load && g.side.stock[0] == 9 && g.t.market.request.quantity == 9,
        "hiring the carrier consumed a meal from a promised shipment");
  g.input();
  g.side.stock[0] = full;
  g.send({Verb::Cancel, 0, 0, {}, {market}});
  g.send({Verb::Buy, int(Resource::Barley), 3, {}, {market}});
  reject(sale);
  check(g.t.market.request.good == Resource::Barley && g.t.market.request.quantity == 3,
        "existing shipment replaced");
  g.input();
  check(g.t.counter.quantity == 3 && g.prompt().caption.find("Import 3") != std::string::npos,
        "funded load advertised");
  g.send({Verb::Cancel, 0, 0, {}, {market}});
  g.send(sale);
  reject(sale);
  const int wage = g.r().agreement.coins;
  check(g.u.load == sale.rate && g.side.stock[1] == stock - sale.rate && g.u.order.task == Task::Trade,
        "export not loaded");
  const int post = g.u.order.target;
  g.place(g.w.objects[depot].p + Point{0, -g.w.objects[depot].radius() - .77f});
  check(!g.focus().site, "unexchanged shipment diverted to store");
  g.face(post);
  g.input(drive::Use);
  check(g.u.load == sale.rate * sale.serial && g.u.cargo == Resource::Gold && g.u.order.target == market,
        "export not exchanged");
  g.place(g.w.objects[other].p + Point{0, -g.w.objects[other].radius() - .8f});
  check(!g.focus().site, "merchant could give foreign depot coins");
  g.face(depot);
  g.mirror();
  g.input(drive::Use);
  check(!g.u.load && g.logged(Entry::Exported) && g.side.stock[3] == cash - wage + sale.rate * sale.serial,
        "actual coins at alternate store");
  g.input();
  const auto grant = g.action('E', 1);
  g.send(grant);
  g.input(0, 4);
  const auto donation = g.action('F', 1);
  const auto bag = g.r().possessions[Resource::Wood];
  g.send(donation);
  reject(donation);
  check(g.logged(Entry::Donated) && g.r().possessions[Resource::Wood] == bag - 1 &&
            g.side.stock[1] == stock - sale.rate,
        "duplicate public credit");
}

void fittingDelivery() {
  Hands g;
  g.keepBystanders = true;
  const int market = g.spawn(Market, {0, -9});
  const int tailor = g.spawn(Tailor, {8, -10});
  g.step(tickRate);
  g.begin();
  g.face(market);
  constexpr auto fabric = Resource::Cloth;
  auto price = g.t.counter.lines[int(fabric)].buyPrice;
  check(price > 0, "cloth quote");
  g.send(counterOrder(g.t, g.r(), market, CounterAction::Import, int(fabric), 2, price));
  g.face(g.u.order.target);
  g.input(drive::Use);
  g.face(g.side.base);
  g.input(drive::Use);
  g.input();
  g.face(tailor);
  const auto page = counterPage(g.w, g.t, g.u, tailor, 0);
  check(page.jump('Q') == 1, "orders tab");
  const auto cmd = g.action('E', 4);
  const auto slot = people::Slot::Shirt;
  check(cmd.target == int(slot) && cmd.style.fits(people::bodyFor(g.w.personSeed(g.id))),
        "fitted shirt quotation");
  auto bad = cmd;
  bad.style.fit = people::Body(1 - int(cmd.style.fit));
  check(!g.host.request(0, bad).empty(), "mismatched body accepted");
  bad = cmd;
  bad.serial++;
  check(!g.host.request(0, bad).empty(), "stale fitting accepted");
  const auto worn = g.r().clothes[int(slot)];
  const auto purse = g.family().coins;
  g.send(cmd);
  g.mirror();
  g.input(drive::Use, 4);
  check(!g.r().agreement.active() && g.r().preferenceOrder.active(), "controlled resident took own order");
  g.input();
  int maker = 0;
  for (auto &r : g.t.adults)
    if (r.family != g.r().family) {
      maker = r.id;
      break;
    }
  check(maker, "independent maker");
  g.send({Verb::Assign, int(Job::Tailor), 0, {}, {maker}});
  for (int i = 0; i < 45 * tickRate && !g.t.textiles.made; i++)
    g.input();
  check(g.t.textiles.made == 1 && g.logged(Entry::Tailored), "tailor failed to make guest commission");
  const auto &f = g.family();
  const auto item = f.spares[int(slot) + people::garmentCount * int(cmd.style.fit)];
  check(item.serial && item.style == cmd.style && item.maker == maker && g.r().clothes[int(slot)] == worn &&
            !g.r().visit.active() && !g.r().fitting && !g.r().commissionLimit && g.u.controlled(),
        "paid garment did not reach wardrobe");
  check(f.coins == purse - cmd.serial && !f.clothingHeld && g.t.textiles.stock[fabric] == 0,
        "tailor use of purse and supplies");
  g.face(f.house);
  auto change = g.action('E', -1);
  check(change.serial == item.serial && change.verb == Verb::SwapGarment, "wardrobe offered wrong item");
  g.send(change);
  g.mirror();
  check(g.r().clothes[int(slot)] == item && g.u.outfit[slot] == cmd.style,
        "fitted item did not match visible outfit");
}

void rest() {
  Hands g;
  g.step(tickRate);
  g.begin();
  auto &u = g.u;
  const auto home = g.family().house;
  g.face(home);
  u.endurance = 260;
  const auto door = u.p;
  const auto entry = counterOrder(g.t, g.r(), home, CounterAction::Rest);
  g.send(entry);
  check(u.inside == home && u.controlled() && std::ranges::count(g.w.objects[home].sheltered, u.id) == 1,
        "resident entered home");
  check(!g.host.request(0, entry).empty(), "duplicate indoor assignment");
  g.input(0, 12);
  check(g.t.control.stamina > 260 && !u.active() && g.t.control.resident == g.id,
        "sheltered resident did not recover");
  g.mirror();
  g.send(counterOrder(g.t, g.r(), home, CounterAction::Leave));
  check(!u.inside && u.active() && u.controlled() && distance(door, u.p) < .02f && g.w.nav.clear(u.p) &&
            std::ranges::count(g.w.objects[home].sheltered, u.id) == 0,
        "exit did not restore street control");
  g.face(home);
  g.input(0, 4);
  g.send(entry);
  g.step(drive::releaseAfter + 2);
  check(!u.controlled() && !g.t.control.resident && !g.t.counter.site, "stale indoor control");
}

void farCorners() {
  Hands g;
  const int store = g.w.spawn(Depot, 0, {edge - 4, edge - 6});
  const int tree = g.w.spawn(Tree, -1, {-edge + 3, -edge + 9});
  g.begin();
  g.face(store);
  const int stock = g.side.stock[0], carried = g.r().possessions[Resource::Food];
  g.send(g.action('E'));
  g.input(0, 4);
  g.mirror();
  check(g.side.stock[0] == stock - 1 && g.r().possessions[Resource::Food] == carried + 1,
        "store at far edge failed to transfer exactly one item");
  auto &oak = g.w.objects[tree];
  g.place(oak.p + Point{0, -1.57f});
  g.input(0, 4);
  check(g.focus().site == tree && g.w.sight[0].at(oak.p) == 2, "no first-person sight at far edge");
  const int wood = oak.amount;
  g.input(drive::Personal, 20);
  check(g.u.load == 2 && oak.amount == wood - 2 && g.r().agreement.personal(),
        "personal work lost the harvest at opposite map edge");
  g.mirror();
  g.input();
  g.mirror();
  check(g.u.order.task == Task::Deposit && g.u.order.target == g.family().house,
        "private load lost its delivery address");
  const int load = g.u.load;
  g.place(g.w.objects[store].p + Point{0, -g.w.objects[store].radius() - .77f});
  check(!g.focus().site, "a public depot intercepted a private delivery");
  g.input(drive::Use);
  check(g.u.load == load && g.u.order.target == g.family().house, "private goods left at wrong building");
}

void screenKeys() {
  // Exercise the live input path without creating a window or a renderer.
  Session session;
  check(session.start(), "open local session");
  Screen screen;
  FirstPerson fp(session, screen);
  fp.configure(nullptr, true);
  auto &w = *session.world;
  int id = session.ledger()->adults.front().id;
  auto &u = w.objects[id];
  auto advanceFrame = [&]() {
    session.update(.051);
    fp.update(.051f);
  };
  auto key = [&](int code) { fp.input({Signal::KeyDown, code, {}}); };
  fp.request(id);
  advanceFrame();
  check(fp.active(), "live possession");
  int store = w.spawn(Depot, 0, {0, -31});
  auto &b = w.objects[store];
  u.p = u.prev = u.anchor = b.p + Point{0, -b.radius() - .72f};
  w.rebuild();
  fp.look(0, -.1f);
  advanceFrame();
  fp.input({Signal::KeyDown, 'R', {}}, false);
  check(!fp.counter(), "hidden HUD cannot open an invisible interface");
  key('R');
  check(fp.counter() == store && fp.selection() == 0, "open counter");
  key(Key::Right);
  check(fp.selection() == 1, "next item");
  int before = session.ledger()->find(id)->possessions[Resource::Wood];
  key('E');
  advanceFrame();
  check(session.ledger()->find(id)->possessions[Resource::Wood] == before + 1,
        "live key made exactly one allocation");
  check(u.stance == Stance::Ready, "counter key did not start work");
  key(Key::Escape);
  check(!fp.counter() && fp.active(), "escape closes counter first");
  key('R');
  check(!fp.selection(), "fresh panel starts on first item");
  fp.look(pi, -.1f);
  advanceFrame();
  check(!fp.counter(), "look away closes panel");
  fp.look(0, -.1f);
  key('R');
  key('W');
  check(!fp.counter(), "moving closes panel");
  fp.input({Signal::KeyUp, 'W', {}});
  int market = w.spawn(Market, 0, {18, -31});
  int tower = w.spawn(Tower, 0, {31, -31});
  auto stand = [&](int site) {
    auto &building = w.objects[site];
    u.p = u.prev = u.anchor = building.p + Point{0, -building.radius() - .72f};
    w.rebuild();
    fp.look(0, -.12f);
    advanceFrame();
  };
  for (int i = 0; i < 5; i++)
    advanceFrame();
  key('R');
  key(Key::Right);
  key('F');
  advanceFrame();
  check(session.ledger()->find(id)->possessions[Resource::Wood] == before,
        "encampment can donate without a house");
  key(Key::Escape);
  stand(market);
  key('R');
  key(Key::Right);
  key('Q');
  check(fp.counter() == market && fp.selection() == int(std::size(goods)) + 1, "jump to town freight");
  key('Q');
  check(fp.selection() == 1, "freight return did not preserve the chosen item");
  key(Key::Escape);
  for (int i = 0; i < 4; i++)
    advanceFrame();
  stand(tower);
  key('R');
  key('Q');
  check(fp.selection() == 2, "tower offers shelter without scrolling");
  key(Key::Escape);
  --w.objects[tower].hp;
  key('R');
  key('Q');
  check(fp.selection() == 1, "shelter remains available during repairs");
  key('E');
  advanceFrame();
  check(fp.active() && !fp.counter() && u.inside == tower, "E took shelter at the tower");
  auto threshold = u.p;
  key('W');
  fp.input({Signal::LeftDown, 0, {}});
  advanceFrame();
  check(u.inside == tower && u.p == threshold && u.stance == Stance::Ready,
        "movement or attack while sheltered");
  key('E');
  advanceFrame();
  check(!u.inside && u.active() && u.controlled() && u.p == threshold,
        "E regained control outside the tower");
  advanceFrame();
  check(u.p == threshold && u.stance == Stance::Ready, "indoor input leaked into the street");
  key('V');
  advanceFrame();
  check(!fp.active() && !fp.counter() && !session.ledger()->control.resident, "return to RTS");
}
} // namespace

int main() {
  forgeAndTrain();
  atCounters();
  workSites();
  shearOne();
  sowerHandover();
  unavailable();
  freight();
  kitchenReserve();
  rest();
  fittingDelivery();
  farCorners();
  screenKeys();
  std::puts("First-person workshops, exchange and production passed");
}
