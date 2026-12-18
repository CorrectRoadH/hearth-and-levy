#include "rts/world.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <iostream>
using namespace battle;
using namespace battle::rts;
using enum Kind;
void require(bool ok,const char* reason){if(!ok){std::fprintf(stderr,"FAILED %s\n",reason);std::exit(1);}}
void summary(const World& world){
 std::printf("%4d s ", world.tick/tickRate);
 for(int i=0;i<players;i++){
   auto& side=world.sides[i];auto& s=side.stock;
   if(!world.config.slots[i].active())continue;
   std::printf(" | %d pop%3d/%3d w%2d b%2d t%3d k%3d $%d/%d/%d/%d hp%d",i,side.population,side.capacity,
    world.count(i,Worker),side.raised,side.trips,side.slain,s[0],s[1],s[2],s[3],world.objects[side.base].hp);
 }
 std::puts("");
}
int main(int argc,char** argv){
  Settings opts;
  if(argc>1){
    int count=argc>2?std::atoi(argv[2]):2;
    for(int i=1;i<count;i++)opts.slots[i].seat=i==1?Seat::Normal:Seat::Hard;
    opts.map=Map(argc>3?std::atoi(argv[3])%3:0);
    opts.seed=argc>4?std::atoi(argv[4]):913;
    opts.slots[0].faction=Faction(argc>5?std::atoi(argv[5])%3:0);
    opts.slots[1].faction=Faction(argc>6?std::atoi(argv[6])%3:1);
  }
  World w(opts);
  w.sides[0].automated=true;
  auto start=std::chrono::steady_clock::now();
  int maxTicks=tickRate*(argc>1?std::atoi(argv[1]):490);
  for(int i=0;i<maxTicks&&!w.finished();i++){
    w.step();
    if(i%(60*tickRate)==0 && argc>1) summary(w);
    if(i%20==0){
      for(auto& s:w.sides){
        for(auto n:s.stock)require(n>=0,"negative resource");
        require(s.population>=0 && s.population<=opts.limit && s.capacity>=0,"invalid population");
      }
      for(int id:w.actors){
        auto& a=w.objects[id];
        require(std::isfinite(a.p.x)&&std::isfinite(a.p.z)&&std::abs(a.p.x)<edge&&std::abs(a.p.z)<edge,"actor bounds");
      }
    }
  }
  summary(w);
  double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  std::cout<<std::format("Winner {}  hash {:016x}  {:.2f} ms  {:.3f} ms/tick  {} paths, {} cells\n",
    w.winner,w.digest(),ms,ms/w.tick,w.nav.searches,w.nav.visits);
  if(argc==1)for(int i=0;i<2;i++){
    auto& s=w.sides[i];
    require(s.collected[0]>200 && s.collected[1]>200,"idle economy");
    require(s.trips>0 && s.earned>0,"no trade");
    require(s.raised>=4&&s.trained>=8,"no expansion");
    require(s.slain>0,"no fighting");
  }
}
