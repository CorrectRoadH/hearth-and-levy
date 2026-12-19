#include "town_fixture.hpp"

using namespace town_test;
namespace {
struct Trading:Game{
  int market;
  explicit Trading(Point at={0,-9}):market(spawn(Market,at)){
    keepBystanders=true;
    spawn(Farm,{-8,-8});
    send({Verb::Charter,int(Charter::Wages)});
    send({Verb::Reserve,int(Resource::Wood),125});
    step(tickRate);
  }
  void request(Verb v,Resource good,int units){
    send({v,int(good),units,{},{market}});
    set(Job::Trade);
  }
};
void honestTrade(){
  Trading g;
  auto& post=g.host.exchange().stock;
  int initial=post[Resource::Gold];
  int quote=g.t.market.postSell[Resource::Stone];
  int wood=g.side.stock[1];
  g.request(Verb::Sell,Resource::Stone,11);
  check(g.side.stock[2]==45&&g.side.stock[3]==100,"immediate sale");
  g.until([&]{return g.r().agreement.stage==Delivery::Export;});
  check(g.u.load==11&&g.u.cargo==Resource::Stone&&g.side.stock[2]==34,"outbound stock");
  check(g.side.stock[3]==97&&post[Resource::Gold]==initial-11*quote&&post[Resource::Stone]==120,
        "post did not reserve cash");
  g.until([&]{return g.r().agreement.stage==Delivery::Returning;});
  check(g.u.cargo==Resource::Gold&&g.u.load==quote*11&&post[Resource::Stone]==131&&
        !g.side.trips&&g.side.stock[3]==97,"trade credited remotely");
  g.until([&]{return g.side.trips==1;});
  check(!g.u.load&&g.side.earned==11*quote&&g.side.stock[3]==97+quote*11&&
        g.family().coins==21&&g.logged(Entry::Exported),"trade proceeds or wages");
  check(g.side.stock[1]==wood,"sold another good");
  int price=g.t.market.postBuy[Resource::Ore];
  g.request(Verb::Buy,Resource::Ore,7);
  g.until([&]{return g.r().agreement.stage==Delivery::Import;});
  check(g.u.load==price*7&&g.u.cargo==Resource::Gold&&!g.side.ore&&post[Resource::Ore]==65,
        "import not backed by stock");
  g.until([&]{return g.r().agreement.stage==Delivery::Returning;});
  check(g.u.load==7&&g.u.cargo==Resource::Ore&&post[Resource::Gold]==initial-11*quote+price*7,
        "post not paid");
  g.until([&]{return g.side.trips==2;});
  check(g.side.ore==7&&g.side.earned==11*quote&&g.logged(Entry::Imported),"ore import credited as gold");
}
void recallAndLoss(){
  Trading g;
  int original=g.host.exchange().stock[Resource::Gold];
  g.request(Verb::Sell,Resource::Stone,15);
  g.until([&]{return g.r().agreement.stage==Delivery::Export;});
  g.step(tickRate);g.stop();g.stop();
  check(g.host.exchange().stock[Resource::Gold]==original,"recall refunded twice");
  g.until([&]{return !g.u.load;});
  check(g.side.stock[2]==45&&g.side.stock[3]==100&&!g.t.heldCoins&&!g.side.trips,"failed export returned wrong item");
  g.request(Verb::Buy,Resource::Ore,4);
  g.until([&]{return g.r().agreement.stage==Delivery::Import;});
  g.step(tickRate);g.w.objects[g.market].hp=0;
  g.until([&]{return !g.u.load;});
  check(g.host.exchange().stock[Resource::Ore]==72&&g.side.stock[3]==100&&!g.side.ore&&
        !g.side.trips,"destroyed market trapped funds");
  Trading dead;
  dead.request(Verb::Sell,Resource::Stone,12);
  dead.until([&]{return dead.r().agreement.stage==Delivery::Export;});
  dead.u.hp=0;dead.step();
  check(dead.host.exchange().stock[Resource::Gold]==original&&dead.side.stock[2]==33&&
        dead.side.stock[3]==100&&dead.logged(Entry::Lost),"dead trader sold a lost shipment");
}
void localMarket(){
  // A neighbourhood stall lets the seller complete both deliveries
  // before the second meal creates demand for an unrelated food trip.
  Trading g({-13,3});
  for(auto& f:g.t.families){
    Command order{Verb::Household,int(HouseRule::Meals),1,{},{f.house}};
    order.serial=f.id;g.send(order);
  }
  g.personal(Job::Timber);
  g.until([&]{return g.r().possessions[Resource::Wood]==7;});
  int price=g.t.market.price[Resource::Wood];
  int money=g.side.stock[3],wood=g.side.stock[1];
  g.stop();
  g.until([&]{return g.r().visit.action==Allocation::Neighbour;});
  // Hold unrelated workers for the rest of the delivery. Otherwise the
  // treasury can fund a second work contract before the seller arrives.
  Command others{Verb::Hold};
  for(auto& worker:g.t.adults)if(worker.id!=g.id)others.ids.push_back(worker.id);
  g.send(others);
  auto* neighbour=g.t.household(g.r().visit.buyer);
  check(neighbour&&g.r().visit.quantity==1&&g.u.load==1&&g.u.cargo==Resource::Wood,
        "seller left without a physical load");
  check(g.t.chest(g.family().house)->stock[Resource::Wood]==1&&neighbour->firewood==0&&
        g.side.stock[3]==money&&g.family().coins==18&&neighbour->coins==18-price,
        "goods or payment arrived before the seller");
  g.until([&]{return g.r().visit.returning;});
  check(g.r().visit.destination==neighbour->house&&!neighbour->firewood&&g.family().coins==18,
        "private sale skipped the walk from market");
  g.until([&]{return g.u.inside==neighbour->house;});
  check(!neighbour->firewood&&g.family().coins==18,"remote payment before unloading");
  g.until([&]{return g.logged(Entry::Barter);});
  check(neighbour->firewood==1&&g.family().coins==18+price,"private settlement");
  g.until([&]{return g.r().visit.action==Allocation::Sell;});
  check(g.r().visit.payment==price*4&&g.u.load==4&&g.side.stock[1]==wood&&
        g.side.stock[3]==money-g.r().visit.payment,"public order was not reserved");
  g.until([&]{return g.logged(Entry::Purchased);});
  check(g.logged(Entry::Barter),"no trades between households");
  check(g.r().possessions[Resource::Wood]==1,"took personal reserve");
  int count=g.side.stock[1]-wood;
  check(count>0&&count<7&&g.side.stock[3]==money-price*count,"public buyer debited wrong purse");
  check(g.family().coins==18+price*(count+1),"seller did not receive payment");
}
void plansAndScarcity(){
  Game g;
  int price=g.t.market.price[Resource::Wood];
  g.send({Verb::Reserve,int(Resource::Wood),350});
  check(g.t.market.price[Resource::Wood]>price&&g.t.market.wanted[Resource::Wood]>=240,"scarcity pricing");
  g.send({Verb::Reserve,int(Resource::Wood),10});
  Point site=g.side.capital+Point{0,-9};
  g.send({Verb::Plan,int(Range),0,site});
  check(g.t.plans.size()==1&&g.t.market.wanted[Resource::Wood]>=35&&!g.w.count(0,Range,false),
        "unfunded site");
  check(!g.host.request(0,{Verb::Project,int(House),0,site}).empty(),"double-booked plot");
  g.send({Verb::Reserve,int(Resource::Gold),100});
  g.step(tickRate*2);
  check(!g.w.count(0,Range,false)&&g.side.stock[1]==110,"unfunded construction");
  g.side.stock[1]=145;g.step(tickRate);
  check(g.t.plans.empty()&&g.w.count(0,Range,false)==1&&!g.side.stock[1],"funded plan not charged exactly once");
}
void commissionedFirewood(){
  Trading g;
  g.personal(Job::Auto);
  g.until([&]{return g.r().agreement.pact==Pact::Household;});
  auto a=g.r().agreement;
  auto* client=g.t.household(a.client);
  check(client&&client->id!=g.family().id&&client->held==a.coins&&client->coins==18-a.coins,
    "customer funds not escrowed");
  check(g.side.stock[3]==100&&!g.t.heldCoins,"taxpayer funded private job");
  auto packet=snapshot(g.w,g.t,0);
  World visitor(config(),[](World& w){w.managed=true;});
  TownView ledger;
  wire::Reader reader(packet.data);receiveView(reader,visitor,ledger,0);
  check(ledger.adults==g.t.adults&&ledger.families==g.t.families,"commission not replicated");
  g.until([&]{return g.logged(Entry::Supplied);});
  check(!client->held&&client->firewood==a.quota&&g.family().coins==18+a.coins&&
        g.side.stock[3]==100&&g.side.stock[1]==110,"wrong account credited by a private contract");
  Trading extinct;
  extinct.personal(Job::Auto);
  extinct.until([&]{return extinct.u.load>0;});
  int customer=extinct.r().agreement.client;
  check(customer!=0,"missing customer");
  for(auto& r:extinct.t.adults)if(extinct.t.families[r.family].id==customer)extinct.w.objects[r.id].hp=0;
  extinct.until([&]{return !extinct.u.load;});
  check(!extinct.t.household(customer)&&extinct.r().possessions[Resource::Wood]>0&&
    extinct.family().coins==36&&!extinct.family().held,"orphaned customer liability");
}
void cartRoutes(){
  Navigation nav;
  nav.obstacle({29,0},spec(Town).radius);
  nav.obstacle({22,0},spec(House).radius);
  Point start{24.5f,-7.5f},end{24.5f,7.5f};
  nav.pave(start,end,1.f,0);
  Route route;
  check(nav.straight(start,end)&&!nav.straight(start,end,Passage::Cart),
        "alley must pass pedestrians only");
  check(nav.find(start,end,route,0,Passage::Cart)&&route.corners.size()>1,
        "trader did not route around narrow street");
  for(auto it=route.corners.rbegin();it!=route.corners.rend();++it){
    check(nav.straight(start,*it,Passage::Cart),"cart shortcut cuts through town");
    start=*it;
  }
  check(distance(start,end)<.01f,"carter never arrived");
  nav.rebuild();
  // A street too narrow for carts must not mark the whole area disconnected.
  for(int y=-int(edge);y<int(edge);++y){
    if(y==0)continue;
    nav.obstacle({.5f,y+.5f},.54f);
  }
  start={-3.5f,.5f};end={3.5f,.5f};
  check(!nav.find(start,end,route,0,Passage::Cart),"cart used a pedestrian gate");
  const auto visited=nav.visits;
  check(!nav.find(end,start,route,0,Passage::Cart)&&nav.visits==visited,"repeated cart flood");
  check(!nav.separated(start,end)&&nav.find(start,end,route,0),"cart failure stranded a walker");
  nav.rebuild();
  check(nav.find(start,end,route,0,Passage::Cart),"cart clearance stale after demolition");
}
void competingBuyers(){
  auto settings=config();
  settings.slots[2].seat=Seat::Human;
  World w(settings,[](World& w){
    village(w);
    auto& side=w.sides[2];
    side.defeated=-1;
    side.stock={80,110,45,100};
    side.capital={0,39};
    side.base=w.spawn(Town,2,side.capital);
    w.spawn(House,2,{-8,40});
    w.spawn(Worker,2,{0,33});
    for(int i=0;i<3;i++){
      auto at=w.sides[i].capital;
      w.spawn(Market,i,at+Point{0,-9});
      w.spawn(Farm,i,at+Point{-8,-8});
    }
  });
  Community host(w);
  int baseline=coins(w,host);
  int market[3],worker[3];
  for(int i=0;i<3;i++){
    market[i]=w.nearest(i,w.sides[i].capital,Market);
    worker[i]=host.view(i).adults[0].id;
    Command hold{Verb::Hold};
    for(auto& r:host.view(i).adults)hold.ids.push_back(r.id);
    check(host.request(i,hold).empty(),"hold competitors");
    check(host.request(i,{Verb::TradePolicy,0}).empty(),"manual market");
  }
  auto step=[&]{host.step();check(coins(w,host)==baseline,"money changed during player trade");};
  Command offer{Verb::Offer,int(Resource::Stone),10,{},{market[2]},false,3};
  check(host.request(2,offer).empty(),"post lot");
  int serial=host.view(2).market.listings[2].serial;
  check(serial&&w.sides[2].stock[2]==35&&!host.view(0).market.listings[2].serial,
      "uncharted market or unreserved offer");
  check(!host.request(0,{Verb::TakeOffer,2,serial,{},{market[0]}}).empty(),"took unseen offer");
  for(int i=0;i<2;i++)w.sight[i].reveal(w.objects[market[2]].p,6);
  step();
  check(host.request(2,{Verb::Withdraw,0,serial,{},{market[2]}}).empty()&&w.sides[2].stock[2]==45,"withdrawal");
  check(host.request(2,offer).empty(),"relist");
  check(!host.request(0,{Verb::TakeOffer,2,serial,{},{market[0]}}).empty(),"stale acceptance");
  serial=host.view(2).market.listings[2].serial;
  for(int i=0;i<2;i++){
    check(host.request(i,{Verb::TakeOffer,2,serial,{},{market[i]}}).empty(),"queue competitive purchase");
    check(host.request(i,{Verb::Assign,int(Job::Trade),0,{},{worker[i]}}).empty(),"commission buyer");
  }
  int winner=-1;
  for(int n=0;n<tickRate*12&&winner<0;n++){
    step();
    for(int i=0;i<2;i++)if(w.objects[worker[i]].load)winner=i;
  }
  check(winner>=0&&!host.view(2).market.listings[2].serial&&!host.view(1-winner).market.request.quantity,
        "competing requests not retired");
  check(!host.request(2,{Verb::Withdraw,0,serial,{},{market[2]}}).empty(),"seller withdrew shipped lot");
  check(w.sides[2].stock[3]==100&&w.sides[winner].stock[2]==45,"premature player trade");
  // Leave time to detour around the keep on both legs of a 97 m journey.
  auto& cart=w.objects[worker[winner]];
  for(int n=0;n<tickRate*80&&!w.sides[winner].trips;n++){
    step();
    check(cart.stuck<tickRate,"cart jammed between keep and cottage");
  }
  check(w.sides[winner].trips==1&&w.sides[winner].stock[2]==55&&w.sides[1-winner].stock[2]==45&&
        w.sides[2].stock[2]==35&&w.sides[2].earned==30,"seller and buyer did not settle once");
}
void networkProjection(){
  Trading g;
  g.send({Verb::Pledge,int(Job::Trade),1});
  g.send({Verb::Plan,int(Tower),0,g.side.capital+Point{0,12}});
  g.request(Verb::Sell,Resource::Stone,8);
  g.until([&]{return g.r().agreement.stage==Delivery::Export;});
  g.w.sight[1].reveal(g.u.p,14);
  World mirror(config(),[](World& w){w.managed=true;});
  TownView ledger;
  auto msg=snapshot(g.w,g.t,0);
  wire::Reader read(msg.data);
  receiveView(read,mirror,ledger,0);
  check(ledger.adults==g.t.adults&&ledger.families==g.t.families&&ledger.history==g.t.history&&
        ledger.market==g.t.market&&ledger.plans.size()==1&&ledger.heldCoins==g.t.heldCoins,
        "private ledger failed to round trip");
  check(mirror.objects[g.id].load==8,"owner cannot see cargo");
  World rival(config(),[](World& w){w.managed=true;});
  TownView other;
  auto publicMsg=snapshot(g.w,g.host.view(1),1);
  wire::Reader publicReader(publicMsg.data);receiveView(publicReader,rival,other,1);
  check(rival.valid(g.id)&&!rival.objects[g.id].load&&!other.find(g.id)&&!rival.sides[0].stock[3],
        "rival discovered cargo or private finances");
  auto invalid=[&](wire::Bytes bytes){
    try{wire::Reader reader(bytes);receiveView(reader,mirror,ledger,0);}
    catch(const wire::Error&){return true;}
    return false;
  };
  auto corrupt=msg.data;
  corrupt[5]=0;check(invalid(corrupt),"old schema accepted");
  for(size_t n:{7u,71u,202u,unsigned(msg.data.size()-3)}){
    auto truncated=msg.data;truncated.resize(n);
    check(invalid(truncated),"truncated snapshot accepted");
  }
}
}
int main(){
  honestTrade();recallAndLoss();localMarket();plansAndScarcity();commissionedFirewood();cartRoutes();competingBuyers();networkProjection();
  std::puts("Shipment escrow, private sales, loss, projects, pricing and view privacy passed.");
}
