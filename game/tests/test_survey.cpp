#include "council_fixture.hpp"

using namespace council_test;
namespace {
struct Site : CouncilGame {
  Point marked=side.capital+Point{6,-43};
  Site(){
    check(w.sight[0].at(marked)==0,"survey site started known");
    check(!host.request(0,{Verb::Plan,int(House),0,marked}).empty(),"queued unseen terrain");
    w.sight[0].reveal(marked,6);
    send({Verb::Plan,int(House),0,marked});
    w.sight[0].remember();
    check(t.plans.size()==1&&w.sight[0].at(marked)==1,"test needs a known site in fog");
    stop();
    until([&]{return r().job==Job::Explore&&r().agreement.publicWork();},6);
    check(w.count(0,House,false)==2&&u.order.task==Task::Move&&distance(u.p,marked)>30,
          "survey produced a remote foundation or skipped the walk");
    mirror();
  }
};
void fund(){
  Site g;
  const auto cost=spec(House).cost;
  int wood=g.side.stock[1];
  g.until([&]{return g.t.plans.empty();},45);
  check(g.w.sight[0].at(g.marked)==2&&distance(g.u.p,g.marked)<14&&g.logged(Entry::Scouted),
        "work started without anyone seeing the site again");
  check(g.w.count(0,House,false)==3&&g.side.stock[1]==wood-cost[1],"survey paid twice or lost the plan");
  g.mirror();
}
void cancel(){
  Site g;
  const int wood=g.side.stock[1],cash=g.side.stock[3]+g.t.heldCoins;
  g.send({Verb::CancelPlan,0});
  g.step(tickRate);
  check(g.r().job!=Job::Explore&&!g.logged(Entry::Scouted)&&g.side.stock[1]==wood&&
        g.side.stock[3]+g.t.heldCoins==cash,"unvisited plan paid out after cancellation");
  g.mirror();
}
}
int main(){
  fund();
  cancel();
  std::puts("Surveyor walked to the hidden site. One foundation, escrow returned on cancellation.");
}
