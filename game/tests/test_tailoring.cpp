#include "town_fixture.hpp"

using namespace town_test;
using Wear=battle::people::Slot;
using battle::people::Style;
using battle::people::Pattern;
using battle::people::Quality;
using battle::people::Dye;
namespace {
struct Workshop:Game{
  int pasture=spawn(Pasture,{0,10});
  int loom=spawn(Weaver,{5,-9});
  int vats=spawn(Tannery,{-6,-9});
  // Keep the loom, vats and tailor in one workshop district. The paid
  // handoff and the buyer's walk home must fit before the night shift.
  int shop=spawn(Tailor,{-1,-8});
  int buyer=t.adults[2].id;
  Workshop(){
    keepBystanders=true;
    spawn(Market,{1,-15});spawn(Farm,{-11,-2});
    send({Verb::Charter,int(Charter::Wages)});
    send({Verb::Reserve,int(Resource::Wood),160});
    step(tickRate);
  }
  void order(Wear slot,Style style){
    style.fit=battle::people::bodyFor(buyer+w.config.seed);
    send({Verb::Commission,int(slot),0,{},{buyer},false,0,style});
  }
  void mirror(){
    auto packet=snapshot(w,t,0);
    World guest(config(),[](World& mirror){mirror.managed=true;});
    wire::Reader reader(packet.data);TownView view;
    receiveView(reader,guest,view,0);
    check(view.adults==t.adults&&view.families==t.families&&view.textiles==t.textiles,"clothing replication");
    check(guest.objects[buyer].outfit==w.objects[buyer].outfit&&guest.sheep.size()==4,"outfit or flock missing");
    auto rival=snapshot(w,host.view(1),1);
    World enemy(config(),[](World& mirror){mirror.managed=true;});
    wire::Reader rivalPacket(rival.data);receiveView(rivalPacket,enemy,view,1);
    check(!view.find(buyer)&&!enemy.valid(buyer)&&enemy.sheep.size()==4,"wardrobe leaked through fog");
  }
  const Resident& customer(){return *t.find(buyer);}
  const Family& customerHome(){return t.families[customer().family];}
};
void fieldToFitting(){
  Workshop g;
  auto& stored=g.t.textiles.stock;
  Style desired{Quality::Plain,Pattern::Solid,Dye::Flax,1,battle::people::bodyFor(g.buyer+g.w.config.seed)};
  g.order(Wear::Shirt,desired);
  auto previous=g.customer().clothes[1];
  check(g.customer().want.active()&&g.customer().clothes[1]==previous,"wish granted without work");
  g.set(Job::Shepherd);
  g.until([&]{return g.r().agreement.craft.animal>0;});
  int animal=g.r().agreement.craft.animal;
  auto& ewe=*std::ranges::find(g.w.sheep,animal,&Sheep::id);
  check(ewe.shearer==g.id&&ewe.fleece==100,"no shearing reservation");
  g.stop();
  check(!ewe.shearer&&ewe.fleece==100&&!stored[Resource::Wool],"cancelled shepherd clipped wool");
  g.set(Job::Shepherd);
  g.until([&]{return g.u.load!=0;});
  check(g.u.load==4&&g.u.cargo==Resource::Wool&&!stored[Resource::Wool],"wool before delivery");
  check(g.t.textiles.shorn==1&&g.logged(Entry::Sheared),"missing shearing record");
  g.set(Job::Weave);
  g.until([&]{return stored[Resource::Wool]==4;});
  g.until([&]{return g.r().agreement.good==Resource::Cloth;});
  check(stored[Resource::Wool]==1&&!stored[Resource::Cloth],"loom did not reserve wool");
  g.stop();
  check(stored[Resource::Wool]==4,"wool refund");
  g.set(Job::Weave);g.until([&]{return stored[Resource::Cloth]==2;});
  g.set(Job::Tailor);
  g.until([&]{return g.customer().fitting!=0;});
  check(!stored[Resource::Cloth]&&g.customerHome().clothingHeld>0&&g.t.heldCoins==2,"unfunded fitting");
  g.mirror();
  int paid=g.customerHome().clothingHeld;
  int remaining=g.customerHome().coins;
  auto beforeCancel=g.customer().clothes[1];
  g.stop();
  check(!g.customer().fitting&&!g.customerHome().clothingHeld&&g.customerHome().coins==remaining+paid&&
        stored[Resource::Cloth]==2&&g.customer().clothes[1]==beforeCancel,"cancelled fitting lost property");
  g.set(Job::Tailor);g.until([&]{return g.t.textiles.made==1;});
  check(g.customer().visit.changing()&&g.customer().clothes[1].serial==previous.serial,"changed before going home");
  g.until([&]{return g.w.objects[g.buyer].inside==g.customerHome().house;});
  check(g.customer().clothes[1].serial==previous.serial,"changed at the door");
  g.mirror();
  g.until([&]{return !g.customer().visit.active();});
  auto item=g.customer().clothes[1];
  check(item.style==desired&&item.maker==g.id&&item.serial!=previous.serial&&item.condition>=97,"wrong garment");
  check(g.w.objects[g.buyer].outfit[Wear::Shirt]==desired&&!g.customerHome().clothingHeld&&
    !g.customer().preferenceOrder.active(),"outfit not equipped or order still held");
  check(!stored[Resource::Cloth]&&g.customerHome().spares[1+4*int(previous.style.fit)].serial==previous.serial,"waste or duplication");
  g.mirror();
}
void leatherAndCosts(){
  Workshop g;
  auto& stock=g.t.textiles.stock;
  g.order(Wear::Boots,{Quality::Plain,Pattern::Solid,Dye::Umber,1});
  g.set(Job::Tan);g.until([&]{return stock[Resource::Leather]>=3;});
  g.set(Job::Tailor);
  check(stock[Resource::Hide]==1&&g.side.stock[1]==109&&stock[Resource::Leather]==3,"tannery recipe");
  g.until([&]{return g.t.textiles.made==1;});
  g.until([&]{return !g.customer().visit.active();});
  check(g.customer().clothes[3].maker==g.id&&stock[Resource::Leather]==2,"boots not made from hides");
  Request fine{Wear::Legs,{Quality::Fine,Pattern::Embroidery,Dye::Madder,2}};
  check(recipe(fine)[Resource::Leather]==1&&recipe(fine)[Resource::Dye]==3&&
        recipe(fine)[Resource::Cloth]==5,"fine garment requirements");
  fine.style.fit=battle::people::bodyFor(g.buyer+g.w.config.seed);
  g.order(fine.slot,fine.style);
  g.step(2*tickRate);
  check(!g.customer().fitting&&g.customer().preferenceOrder==fine,"unaffordable order");
  Command invalid{Verb::Commission,int(Wear::Shirt),0,{},{g.buyer}};
  invalid.style.cut=255;
  check(!g.host.request(0,invalid).empty(),"invalid cut");
  invalid.style=fine.style;invalid.ids={g.host.view(1).adults.front().id};
  check(!g.host.request(0,invalid).empty(),"ordered from a rival's purse");
}
void runningTown(){
  auto options=config();
  World w(options,Community::found);
  Community host(w);
  auto& t=host.view(0);
  check(host.request(0,{Verb::Pledge,int(Job::Shepherd),1}).empty(),"shepherd incentive");
  int initial=coins(w,host);
  bool wore=false,flockGrew=false,loom=false;
  // A fresh settlement first feeds and houses its founders. Allow the
  // same growth window as the long-running household test, ending once
  // the first whole wool-to-garment chain and a birth have been observed.
  for(int n=0;n<Community::day*24;n++){
    host.step();
    if(w.tick%tickRate)continue;
    check(coins(w,host)==initial,"profit minted in autonomous town");
    wore|=t.textiles.made>0;flockGrew|=t.textiles.births>0;
    for(auto& r:t.adults)loom|=r.job==Job::Weave;
    if(wore&&flockGrew&&loom&&t.textiles.shorn>0)break;
    if(n%(Community::day)==tickRate-1)std::printf("day %d, sheep %zu, shorn %d, loom %d, tailor %d, sewn %d\n",
      n/Community::day+1,w.sheep.size(),t.textiles.shorn,w.count(0,Weaver),w.count(0,Tailor),t.textiles.made);
  }
  check(wore&&flockGrew&&loom&&t.textiles.shorn>0,"household demand failed to create garments");
}
}
int main(){
  fieldToFitting();leatherAndCosts();runningTown();
  std::puts("Shearing, looms, leather, customer receipts, personal clothes, replacement and replication passed.");
}
