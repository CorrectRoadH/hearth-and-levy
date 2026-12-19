#include "rts/session.hpp"
#include <cstdio>
#include <chrono>
#include <thread>
#include <cstdlib>
using namespace battle::rts;
using namespace std::chrono_literals;
void check(bool ok,const char* why){
  if(!ok){std::fprintf(stderr,"FAILED %s\n",why);std::exit(1);}
}
Command train(const Session& s){
  return {Verb::Train,int(Kind::Worker),0,{},{s.world->sides[s.local].base}};
}
void process(bool server,int port,bool fourth=false){
  Session s;
  if(server){
    check(s.host(port,true),"bind");
    s.settings.slots[1].seat=Seat::Open;
    s.settings.slots[3].seat=Seat::Hard;
    std::printf("LISTENING %d\n",s.port());std::fflush(stdout);
  }else check(s.join("127.0.0.1:"+std::to_string(port),fourth?"South":"North",fourth?Faction::Greek:Faction::Rome),"dial");
  bool started=false,readied=false,ordered=false;
  auto deadline=std::chrono::steady_clock::now()+30s;
  while(std::chrono::steady_clock::now()<deadline){
    s.update(started&&server&&s.world->tick<600?.05:0);
    if(!s.online()){std::fprintf(stderr,"Left %s\n",s.status.c_str());break;}
    if(server&&!started&&s.settings.slots[1].ready&&s.settings.slots[2].ready){
      check(s.start(false),"multiplayer start");started=true;
    }
    if(!server && s.mode==Mode::Guest && !readied){
      auto me=s.settings.slots[s.local];me.ready=true;me.team=s.local;s.ready(me);
      s.say("Ready");readied=true;
    }
    if(s.world){
      if(!ordered){s.command(train(s));ordered=true;}
      if(s.world->tick==600){
        for(int i=0;i<3;i++)check(s.world->sides[i].trained==1,"order delivery");
        std::printf("tick=%d slot=%d digest=%016llx verified=%u\n",s.world->tick,s.local,
                    (unsigned long long)s.world->digest(),s.verified);
        if(server)std::this_thread::sleep_for(150ms);
        else check(s.verified==6,"missing state verification");
        return;
      }
    }
    std::this_thread::sleep_for(1ms);
  }
  check(false,"network process timeout");
}
int main(int argc,char** argv){
  if(argc>2){process(std::string_view(argv[1])=="host",std::atoi(argv[2]),argc>3);return 0;}
  Session host,guest,third;
  check(!guest.join("127.0.0.1:66g","A",Faction::Rome),"invalid port");
  check(host.host(0,true),"start local listener");
  auto address="127.0.0.1:"+std::to_string(host.port());
  check(guest.join(address,"Guest",Faction::Greek),"guest join");
  check(third.join(address,"Peer",Faction::Rome),"peer join");
  auto pump=[&](int n){while(n--){host.update(0);guest.update(0);third.update(0);std::this_thread::sleep_for(1ms);}};
  pump(40);
  check(guest.mode==Mode::Guest&&third.mode==Mode::Guest&&guest.local!=third.local,"unique slots");
  check(!host.start(false),"cannot start with unready guests");
  int peer=third.local;
  for(Session* g:{&guest,&third}){
    auto me=g->settings.slots[g->local];me.ready=true;g->ready(me);
  }
  guest.say("Check in");pump(30);
  check(host.chat.size()==1&&third.chat.size()==1,"chat broadcast");
  check(host.start(false),"ready match");pump(25);
  check(guest.world&&third.world,"match begin");
  guest.command(train(host)); // Authenticated as the guest. Cannot train in the host's building.
  guest.command(train(guest));third.command(train(third));pump(20);
  host.update(.1);pump(20);
  check(host.world->sides[0].reserved==0 && host.world->sides[peer].reserved==1,"slot ownership");
  host.pause(true);pump(10);
  host.update(1);check(guest.paused && host.world->tick==2,"shared pause");
  host.pause(false);pump(10);
  third.leave();
  pump(16);
  for(int n=0;n<100;n++){host.update(.25);guest.update(.25);}
  pump(30);
  check(guest.world&&guest.world->sides[peer].automated,"AI takeover");
  check(guest.verified>=5 && host.world->digest()==guest.world->digest(),"peer sync");
  host.lobby();pump(20);
  check(!guest.world&&guest.mode==Mode::Guest&&!guest.settings.slots[guest.local].ready,"rematch");
  host.leave();pump(20);
  check(guest.mode==Mode::Local,"host drop");
  check(host.start(false),"solo game");
  host.command(train(host));host.update(30);
  auto f=std::filesystem::temp_directory_path()/"hearth-and-levy-test-roundtrip.bin";
  check(host.save(f),"save");
  auto before=host.world->digest();host.update(12);
  check(host.load(f)&&host.world->digest()==before,"restore snapshot");
  std::filesystem::remove(f);
  std::puts("Connection, readiness, chat, slot validation, pause, AI takeover, rematch and save passed.");
}
