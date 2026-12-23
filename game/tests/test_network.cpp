#include "rts/session.hpp"
#include "town/view.hpp"
#include <algorithm>
#include <cstdio>
#include <chrono>
#include <string_view>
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
// A guest that takes nothing for a while stays in the match and then sees its latest state.
void hiccup(){
  Session h,g;
  check(h.host(0,true),"host for a slow guest");
  h.settings.map=Map::Frontier;h.settings.slots[1].seat=Seat::Open;
  check(g.join("127.0.0.1:"+std::to_string(h.port()),"Slow",Faction::Rome),"slow dial");
  const auto both=[&](auto&& done,const char* why){
    for(int i=0;i<8000&&!done();++i){h.update(0);g.update(0);std::this_thread::sleep_for(1ms);}
    check(done(),why);
  };
  both([&]{return g.mode==Mode::Guest;},"slow join");
  auto me=g.settings.slots[1];me.ready=true;g.ready(me);
  both([&]{return h.settings.slots[1].ready;},"slow ready");
  check(h.start(),"start with a slow guest");
  both([&]{return g.world&&g.verified;},"first view");
  size_t bytes=0;
  const auto run=[&](int ticks){
    for(int i=0;i<ticks;++i){
      h.update(1./tickRate);
      if(i%50==0){
        // The host's own view is about as large.
        bytes+=50*snapshot(*h.world,*h.ledger(),0).data.size();
      }
    }
  };
  run(1500);
  check(bytes>20'000'000,"more than any system holds back");
  check(h.settings.slots[1].seat==Seat::Human&&g.world->tick<h.world->tick,"a hiccup lost the guest");
  h.pause(true);
  both([&]{return g.world->tick==h.world->tick&&g.paused;},"the latest view never came");
  check(g.world->sides[1].stock==h.world->sides[1].stock&&int(g.ledger()->adults.size())==h.world->sides[1].population,
        "the view is out of date");
  h.pause(false);
  const int before=g.world->tick;
  for(int i=0;i<60;++i){h.update(1./tickRate);for(int n=0;n<200&&g.world->tick<h.world->tick;++n){g.update(0);std::this_thread::sleep_for(1ms);}}
  check(g.world->tick==before+60,"the match does not go on");
  std::printf("Slow guest caught up after %zu MB\n",bytes/1'000'000);
}
// Neither side of a mismatch is left guessing.
// What one side says or hears must never reach the others.
void confidences(){
  Session h,a,b;
  check(h.host(0,true),"host for three towns");
  for(int i=1;i<3;++i){h.settings.slots[i].seat=Seat::Open;h.settings.slots[i].team=1;}
  const auto address="127.0.0.1:"+std::to_string(h.port());
  const auto until=[&](auto&& done,const char* why){
    for(int i=0;i<8000&&!done();++i){for(Session* s:{&h,&a,&b})s->update(0);std::this_thread::sleep_for(1ms);}
    check(done(),why);
  };
  check(a.join(address,"First",Faction::Rome),"first ally");
  until([&]{return a.mode==Mode::Guest;},"first ally joins");
  check(b.join(address,"Second",Faction::Greek),"second ally");
  until([&]{return b.mode==Mode::Guest;},"second ally joins");
  // A line to everyone comes last. Whatever was sent before it has arrived by then.
  a.say("The gate is open at dusk",true);
  until([&]{return b.chat.size()==1;},"an ally hears it");
  h.say("Ours alone",true);
  h.say("Good evening");
  until([&]{return a.chat.size()==2&&b.chat.size()==2;},"everyone hears a greeting");
  check(h.chat.size()==2&&h.chat[0].text=="Ours alone"&&h.chat[1].text=="Good evening","the host read a line between allies");
  for(const Session* s:{&a,&b})
    check(s->chat[0].allies&&s->chat[0].slot==1&&!s->chat[1].allies&&s->chat[1].slot==0,"a line went to the wrong side");

  for(Session* s:{&a,&b}){auto me=s->settings.slots[s->local];me.ready=true;s->ready(me);}
  until([&]{return h.settings.slots[1].ready&&h.settings.slots[2].ready;},"allies ready");
  check(h.start(),"start for three towns");
  until([&]{return a.world&&a.verified&&b.world&&b.verified;},"views for three towns");
  const auto heard=[](const Session& s,std::string_view text){
    return std::ranges::any_of(s.world->news,[&](const auto& event){return event.text==text;});
  };
  h.world->notify(1,"Only the first town",{3,4});
  h.world->notify(0,"Only the host",{});
  h.world->notify(-1,"Every town",{});
  h.update(1./tickRate);
  until([&]{return heard(a,"Every town")&&heard(b,"Every town");},"news for everyone");
  check(heard(a,"Only the first town")&&!heard(b,"Only the first town"),"news of one town");
  check(!heard(a,"Only the host")&&!heard(b,"Only the host"),"news of the host");
}
void versions(){
  constexpr auto older=wire::protocol-1;
  Session host;
  check(host.host(0,true),"host for another version");
  Transport caller;
  check(caller.dial("127.0.0.1:"+std::to_string(host.port())),"older dial");
  wire::Bytes answer;
  bool closed=false;
  for(int i=0;i<2000&&!closed;++i){
    host.update(.001);
    for(auto& e:caller.poll()){
      if(e.status==Transport::Status::Connected){
        wire::Writer hello(wire::Message::Hello,older);
        hello.slot({Seat::Human,Faction::Rome,1,"Older"});caller.send(0,hello.data);
      }else if(e.status==Transport::Status::Data)answer=e.data;
      else closed=true;
    }
    std::this_thread::sleep_for(1ms);
  }
  check(closed&&answer.size()>6&&wire::otherVersion(answer)==older&&answer[4]==int(wire::Message::Reject)&&
        answer[5]<=100&&answer[5]==answer.size()-6,"a refusal the older game can read");
  check(std::string(answer.begin()+6,answer.end()).contains("same version"),"name the reason");
  check(host.settings.slots[1].seat!=Seat::Human&&!wire::otherVersion(wire::Writer(wire::Message::Hello).data)&&
        !wire::otherVersion(std::array<uint8_t,8>{1,2,3,4,5,6,7,8}),"only this game has versions");

  for(const bool replies:{true,false}){
    Transport other;
    check(other.listen(0,true),"older host");
    Session guest;
    check(guest.join("127.0.0.1:"+std::to_string(other.port()),"New",Faction::Rome),"join an older host");
    for(int i=0;i<2000&&guest.online();++i){
      guest.update(.001);
      for(auto& e:other.poll())if(e.status==Transport::Status::Data){
        if(replies)other.send(e.peer,wire::Writer(wire::Message::Lobby,older).data);
        else other.drop(e.peer);
      }
      std::this_thread::sleep_for(1ms);
    }
    check(!guest.online()&&guest.status.contains(replies?"another version":"closed the connection"),"tell the guest");
  }
}
int main(int argc,char** argv){
  if(argc>2){process(std::string_view(argv[1])=="host",std::atoi(argv[2]),argc>3);return 0;}
  versions();
  hiccup();
  confidences();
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
  std::puts("Connection, versions, readiness, chat, slot validation, pause, AI takeover, rematch and save passed.");
}
