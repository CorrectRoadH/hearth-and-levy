#include "council_fixture.hpp"
#include "town/armoury.hpp"
using namespace council_test;
namespace {
struct Demo:CouncilGame {
  TownView& ledger=const_cast<TownView&>(t);
  int arsenal=spawn(Armoury,{-1,11});
  int shop=spawn(Market,{8,-9});
  std::vector<int> all;
  int male=0,female=0;
  Demo(){
    for(auto& r:t.adults){
      all.push_back(r.id);
      (jobAllowed(Job::Archer,w.personSeed(r.id))?male:female)=r.id;
    }
    check(male&&female,"fixture requires two distinct fits");
    step(tickRate);
  }
  Command field(FieldOrder code,std::vector<int> who,int target=0,Point goal={}){
    return transmitted({Verb::FieldOrder,int(code),target,goal,who});
  }
  Command goods(Ordnance mode,int person,Resource g,int rate=0) {
    Command c{Verb::Ordnance,int(mode),int(g),{},person?std::vector{person}:std::vector<int>{}};
    c.rate=rate;
    auto copy=transmitted(c);
    check(copy.rate==rate,"order price corrupted");
    return copy;
  }
  void issue(Command c){send(std::move(c));mirror();}
  void reject(Command c) {
    auto people=t.adults;
    auto stock=side.stock;
    auto gear=t.armoury;
    check(!host.request(0,c).empty()&&t.adults==people&&side.stock==stock&&t.armoury==gear,
          "invalid order changed state");
  }
};
void command(){
  Demo g;
  g.set(Job::Timber);
  g.until([&]{return g.r().agreement.active();});
  const int trust=g.family().civic.trust;
  auto old=g.t.adults;
  g.reject(g.field(FieldOrder::Muster,{g.male,g.male}));
  g.reject(g.field(FieldOrder::Muster,{g.id,g.host.view(1).adults.front().id}));
  g.reject(g.field(FieldOrder::Arm,g.all,int(FieldRole::Spear)));
  g.reject(g.field(FieldOrder::Attack,g.all,g.arsenal));
  g.issue(g.field(FieldOrder::Muster,g.all));
  for(auto& r:g.t.adults)check(r.directed&&g.w.objects[r.id].levy&&!r.agreement.active()&&
      !r.visit.active()&&r.fieldRole==FieldRole::Levy,"partly raised group");
  check(g.family().civic.trust==trust-4,"commandeering a job cost wrong family trust");
  Point p=g.side.capital+Point{10,12};
  g.issue(g.field(FieldOrder::Move,g.all,0,p));
  check(g.family().civic.trust==trust-4,"same command cost twice");
  g.until([&]{return std::ranges::all_of(g.all,[&](int id){return distance(g.w.objects[id].p,p)<3;});});
  g.issue(g.field(FieldOrder::Advance,g.all,0,{3,15}));
  for(auto id:g.all)check(g.w.objects[id].order.task==Task::AttackMove,"advance stopped for work");
  g.issue(g.field(FieldOrder::Patrol,g.all,0,{-1,12}));
  g.issue(g.field(FieldOrder::Hold,g.all));
  g.step(3*tickRate);
  for(auto id:g.all)check(g.w.objects[id].order.task==Task::Guard,"watch commandeered militia");
  g.issue(g.field(FieldOrder::Recall,g.all));
  g.issue(g.field(FieldOrder::Release,g.all));
  for(auto& r:g.t.adults)check(!r.directed&&!g.w.objects[r.id].levy,"stand down lost a worker");
}
void train(FieldRole role,Resource article,Kind kind){
  Demo g;
  auto id=g.male;
  auto& r=*g.ledger.find(id);
  auto& u=g.w.objects[id];
  g.ledger.armoury[article]=1;
  g.ledger.armoury[Resource::Gambeson]=1;
  g.ledger.armoury[Resource::Shield]=1;
  g.issue(g.field(FieldOrder::Arm,{id},int(role)));
  check(r.equipping&&u.kind==Worker&&!r.agreement.active(),"training bypassed a trip");
  g.until([&]{return r.agreement.training()&&u.inside==g.arsenal;});
  check(!g.t.armoury[article]&&r.agreement.issue.loan(article)&&u.arms.empty(),"unpaid loan");
  g.issue(g.field(FieldOrder::Move,{id},0,g.side.capital+Point{8,12}));
  check(g.t.armoury[article]==1&&!r.equipping&&!r.agreement.active()&&u.active(),"cancelled drill lost an article");
  g.issue(g.field(FieldOrder::Arm,{id},int(role)));
  g.until([&]{return u.kind==kind;});
  g.step(tickRate);
  check(r.equipped.loan(article)&&u.arms.weapon==article&&r.equipped.loan(Resource::Gambeson)&&
        u.arms.shield==(article==Resource::Sword)&&!u.levy&&r.directed&&!r.equipping,
        "loadout does not match borrowed articles");
  g.mirror();
  g.issue(g.field(FieldOrder::Move,{id},0,g.side.capital+Point{12,-2}));
  g.until([&]{return distance(u.p,g.w.objects[g.arsenal].p)>8;});
  g.issue(g.field(FieldOrder::Release,{id}));
  check(r.visit.action==Allocation::Discharge&&r.equipped.loan(article)&&!g.t.armoury[article],
        "borrowed weapon teleported on release");
  g.until([&]{return !r.directed&&!r.visit.active();});
  check(u.kind==Worker&&u.arms.empty()&&g.t.armoury[article]==1&&g.t.armoury[Resource::Gambeson]==1&&
        g.t.armoury[Resource::Shield]==1,"physical discharge lost gear");
  g.mirror();
}
void ownership(){
  Demo g;
  auto& r=*g.ledger.find(g.female);
  auto& u=g.w.objects[r.id];
  auto& family=g.ledger.families[r.family];
  r.pocket=40;
  family.coins=80;
  g.purse=coins(g.w,g.host);
  for(auto good:militaryGoods)g.ledger.armoury[good]=3;
  g.issue(g.goods(Ordnance::Commission,0,Resource::Bow,6));
  check(g.t.market.goal[Resource::Bow]==6,"stock target not persistent");
  for(auto good:militaryGoods)if(good!=Resource::Sword)g.reject(g.goods(Ordnance::Borrow,r.id,good));
  int price=g.t.market.price[Resource::Sword];
  g.reject(g.goods(Ordnance::Purchase,r.id,Resource::Sword,price+1));
  g.issue(g.goods(Ordnance::Purchase,r.id,Resource::Sword,price));
  check(r.pocket==40-price&&!r.possessions[Resource::Sword]&&r.visit.active(),"no escrow");
  g.until([&]{return !r.visit.active();});
  g.issue(g.field(FieldOrder::Muster,{r.id}));
  check(u.arms.weapon==Resource::Sword&&r.equipped.ownsWeapon()&&!r.possessions[Resource::Sword],
        "owned sword counted twice");
  g.issue(g.field(FieldOrder::Release,{r.id}));
  check(r.possessions[Resource::Sword]==1,"private weapon went to town");
  g.issue(g.field(FieldOrder::Hold,{r.id}));
  price=g.t.market.price[Resource::Mail];
  g.issue(g.goods(Ordnance::Household,r.id,Resource::Mail,price));
  g.until([&]{return r.visit.returning;});
  check(!g.t.chest(family.house)->stock[Resource::Mail],"uncollected mail appeared at home");
  g.until([&]{return r.visit.action!=Allocation::BuyHome;},50);
  check(g.t.chest(family.house)->stock[Resource::Mail]==1&&!u.arms.has(Resource::Mail),
        "family purchase became worn armour");
  g.mirror();
}
}
int main(){
  command();
  train(FieldRole::Sword,Resource::Sword,Guard);
  train(FieldRole::Spear,Resource::WarSpear,Spear);
  train(FieldRole::Archer,Resource::Bow,Bowman);
  ownership();
  std::puts("Field orders, trust, three real training paths, discharge and personal ownership passed.");
}
