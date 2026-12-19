#include "rts/session.hpp"
#include "town_fixture.hpp"
#include <chrono>
#include <thread>

using namespace town_test;
using namespace std::chrono_literals;
namespace {
// A real guest prioritises the watch and timber and stops importing.
// No food is deleted and no political data is assigned by the fixture.
// The host may respond to an actual demand, but it never sees the ballot.
struct Match {
  Session host,guest;
  const TownView& town()const{return *guest.ledger();}
  const World& map()const{return *guest.world;}
  template<class Ready> void wait(Ready ready){
    auto end=std::chrono::steady_clock::now()+20s;
    while(!ready()){
      host.update(0);
      guest.update(0);
      if(!host.online()||!guest.online()||std::chrono::steady_clock::now()>=end){
        std::fprintf(stderr,"Host %s, guest %s\n",host.status.c_str(),guest.status.c_str());
        check(false,"food crisis connection");
      }
      std::this_thread::yield();
    }
  }
  explicit Match(int seed){
    check(host.host(0,true),"start settlement host");
    host.settings.map=Map::Frontier;
    host.settings.seed=seed;
    host.settings.limit=200;
    host.settings.slots[1].seat=Seat::Open;
    check(guest.join("127.0.0.1:"+std::to_string(host.port()),"Woodcutters",Faction::Rome),"join town");
    wait([&]{return guest.mode==Mode::Guest;});
    auto slot=guest.settings.slots[1];
    slot.ready=true;
    guest.ready(slot);
    wait([&]{return host.settings.slots[1].ready;});
    check(host.start(),"found two Frontier towns");
    sync();
    check(host.rate(4),"host test speed");
  }
  void sync(){
    wait([&]{return guest.verified&&guest.world&&guest.world->tick==host.world->tick;});
    check(guest.verified==1u+map().tick&&map().sides[0].stock==Stock{}&&!map().sides[0].base&&
          map().sides[1].stock==host.world->sides[1].stock,"private food stock diverged");
  }
  void step(){
    check(!map().finished(),"unexpected defeat");
    auto tick=map().tick;
    host.update(1./(tickRate*4));
    sync();
    check(map().tick==tick+1,"host clock drift");
  }
  void decide(WarOrder v,int serial=0){
    Command cmd{Verb::War,int(v)};
    cmd.serial=serial;
    guest.command(cmd);
  }
  void opening(){
    std::vector<int> watch,bows,others;
    for(const auto& r:town().adults){
      auto eligible=jobAllowed(Job::Watch,map().personSeed(r.id));
      if(eligible&&watch.size()<12)watch.push_back(r.id);
      else if(eligible&&bows.size()<6)bows.push_back(r.id);
      else others.push_back(r.id);
    }
    check(watch.size()==12&&bows.size()==6,"starting watch");
    guest.command({Verb::TradePolicy,0});
    guest.command({Verb::Assign,int(Job::Watch),0,{},watch});
    guest.command({Verb::Assign,int(Job::Archer),0,{},bows});
    guest.command({Verb::Assign,int(Job::Timber),0,{},others});
    decide(WarOrder::Defend);
  }
  void run(){
    opening();
    int shortage=0,ballot=0,scout=0,alarm=0,delivered=0;
    int demand=0;
    bool voted=false,authorised=false,returned=false;
    int last=-1;
    const auto& w=map();
    const auto& t=town();
    for(int i=0;i<10*Community::day;++i){
      step();
      const auto& c=t.war;
      const auto& d=c.demand[warIndex(Resource::Food)];
      if(w.tick==tickRate){
        check(c.policy==WarPolicy::Defend&&!t.market.automatic&&
              std::ranges::count(t.adults,Job::Watch,&Resident::choice)==12&&
              std::ranges::count(t.adults,Job::Archer,&Resident::choice)==6,"guest priorities failed");
      }
      if(!shortage&&d.shortage())shortage=w.tick;
      if(w.tick%tickRate==0&&int(c.stage)!=last){
        std::printf("At %d stage %d cause %d, hunger %d of %zu, food gap %d, votes %d, block %d, ready %d, sent %d.\n",
                    w.tick,int(c.stage),int(c.reason),t.hungryHomes(),t.families.size(),d.shortage(),d.support,int(c.block),c.ready,c.sent);
        last=int(c.stage);
      }
      if(!authorised)check(!c.declarations&&!host.ledger()->war.incoming[1].tick,"defence order ignored");
      if(c.reason==Resource::Food&&c.stage==WarStage::Petition&&t.famine()&&!authorised){
        if(!ballot){
          check(c.block==WarBlock::DefenceOnly&&shortage&&d.majority(int(t.families.size())),"no household vote");
          ballot=w.tick;
          decide(WarOrder::Consult);
        }else if(c.block==WarBlock::Consent&&w.tick>ballot+2*tickRate){
          check(c.policy==WarPolicy::Consult&&!c.approved,"no consent requested");
          voted=true;
          decide(WarOrder::Delegate);
          authorised=true;
        }
      }
      if(!scout&&c.stage==WarStage::Scout&&c.reason==Resource::Food)scout=w.tick;
      const auto& notice=host.ledger()->war.incoming[1];
      if(!alarm&&notice.tick){
        check(authorised&&voted&&c.declared()&&c.rival==0&&c.reason==Resource::Food&&
              notice.good==Resource::Food&&notice.tick==w.tick&&notice.quantity>0&&notice.quantity<=12&&
              c.away>=2&&c.reserve>0,"invalid declaration or missing town warning");
        alarm=w.tick;
        if(host.world->sides[0].stock[0]>=notice.quantity){
          demand=notice.quantity;
          Command accept{Verb::War,int(WarOrder::Settle),1};
          accept.serial=notice.tick;
          host.command(accept);
        }
      }
      if(alarm&&c.stage==WarStage::Recover){
        returned=true;
        delivered=c.delivered;
        break;
      }
    }
    std::printf("Frontier hunger. First shortage %d, famine ballot %d, scout %d, demand %d, delivered %d, guest ticks %d.\n",
                shortage,ballot,scout,alarm,delivered,w.tick);
    check(0<shortage&&shortage<ballot&&ballot<scout&&scout<alarm&&voted&&returned,"food pressure did not drive a real cross-town conflict");
    check(demand&&delivered==demand&&t.war.outcome==WarOutcome::Treaty&&t.war.away==0,
          "paid food failed to reach the hungry households");
  }
};
}
int main(int argc,char** argv){
  Match game(argc>1?std::atoi(argv[1]):913);
  game.run();
}
