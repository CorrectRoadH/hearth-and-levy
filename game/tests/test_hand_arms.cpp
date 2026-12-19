#include "council_fixture.hpp"

using namespace council_test;
namespace {
using enum Resource;
struct Party:CouncilGame {
  Party(){keepBystanders=true;}
  void order(FieldRole role) {
    send(transmitted({Verb::FieldOrder,int(FieldOrder::Arm),int(role),{},{id}}));
    mirror();
  }
  void release(){
    send(transmitted({Verb::FieldOrder,int(FieldOrder::Release),0,{},{id}}));
    mirror();
  }
  void waitFor(Resource arm){
    until([&]{return !r().equipping;});
    check(u.levy&&u.kind==Worker&&u.arms.weapon==arm&&u.arms==r().equipped.pieces&&
          !r().equipped.borrowed,"civilian field issue");
    mirror();
  }
};

void issued(){
  Party a;
  int wood=a.side.stock[1],stone=a.side.stock[2];
  a.order(FieldRole::Brawler);
  check(a.u.bare()&&a.u.levy&&!a.r().equipping&&!a.u.stones,"fists require no resources");
  a.order(FieldRole::Club);
  check(a.r().equipping&&a.side.stock[1]==wood,"material spent remotely");
  a.step(tickRate/2);
  a.order(FieldRole::Brawler);
  a.step(2*tickRate);
  check(a.u.bare()&&a.side.stock[1]==wood,"interrupted handwork charged");
  a.order(FieldRole::Club);
  a.waitFor(Stick);
  check(a.side.stock[1]==wood-1&&a.logged(Entry::Shaped),"missing physical club");
  int trust=a.family().civic.trust;
  a.order(FieldRole::Thrower);
  a.waitFor(Pebble);
  check(a.u.stones==stonePouch&&a.side.stock[2]==stone-1&&a.r().possessions[Stick]==1,
        "field swap lost or duplicated a club or stones");
  check(a.family().civic.trust==trust,"changing arms penalised family twice");
  // An enemy sees a ready hand, never the contents of the pouch.
  a.w.config.fog=false;
  a.step(4); // Visibility is refreshed every fourth tick.
  check(a.w.sight[1].at(a.u.p)==2,"observer has no line of sight");
  for(int viewer:{0,1}){
    auto blob=snapshot(a.w,a.host.view(viewer),viewer);
    World copy(a.w.config,[](World& w){w.managed=true;});
    TownView priv;
    wire::Reader reader(blob.data);
    receiveView(reader,copy,priv,viewer);
    check(copy.valid(a.id)&&copy.objects[a.id].stones==(viewer?1:stonePouch),"pouch privacy");
  }
  for(int i=0;i<4;++i)a.host.spentStone(a.u);
  a.release();
  check(!a.u.stones&&!a.u.levy&&a.u.arms.empty()&&a.r().possessions[Pebble]==2,"return unused stones");
  a.order(FieldRole::Thrower);
  a.waitFor(Pebble);
  check(a.u.stones==2&&!a.r().possessions[Pebble]&&a.side.stock[2]==stone-1,"reload charged twice");
  for(int i=0;i<4;++i)a.host.spentStone(a.u);
  check(a.u.bare()&&!a.u.stones&&a.r().equipped.pieces.empty(),"empty hand or pouch underflow");
  a.mirror();
  a.order(FieldRole::Club);
  a.waitFor(Stick);
  check(!a.r().possessions[Stick]&&a.side.stock[1]==wood-1,"retrieving a private club cost wood");
  a.release();
}

void foraging(bool club){
  Party a;
  auto type=club?Tree:Rock;
  const int site=a.w.nearest(-1,a.u.p,type);
  check(a.w.valid(site),"fixture missing a reachable natural node");
  a.side.stock[club?1:2]=0;
  const int amount=a.w.objects[site].amount;
  a.order(club?FieldRole::Club:FieldRole::Thrower);
  a.waitFor(club?Stick:Pebble);
  auto& node=a.w.objects[site];
  check(node.amount==amount-1&&distance(a.u.p,node.p)<=node.radius()+1.56f&&
        !a.side.stock[club?1:2]&&a.logged(Entry::Gathered),"local foraging failed conservation or reach");
}

void privateStock(){
  Party a;
  auto& r=const_cast<Resident&>(a.r());
  r.possessions[Stone]=1;
  const auto stone=a.side.stock[2];
  a.order(FieldRole::Thrower);
  a.waitFor(Pebble);
  check(!r.possessions[Stone]&&a.side.stock[2]==stone,"public stock spent before bag");
  a.release();
  check(r.possessions[Pebble]==stonePouch,"unused stones did not return to owner");
  check(!a.host.request(0,transmitted({Verb::Ordnance,int(Ordnance::Borrow),int(Pebble),{},{a.id}})).empty(),
        "improvised weapons must not generate arsenal loans");
  for(auto g:goods)check(a.host.exchange().quote(g,false)>0&&a.host.exchange().quote(g,true)>0,
                         "a saleable good lacks a price");
}
}
int main(){
  issued();
  foraging(true);
  foraging(false);
  privateStock();
  std::puts("Bare hands, interruption, private supplies, club reuse, six throws, wild sources and pouch privacy passed.");
}
