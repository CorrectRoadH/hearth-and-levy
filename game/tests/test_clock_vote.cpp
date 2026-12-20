#include "rts/session.hpp"
#include "town_fixture.hpp"
#include <chrono>
#include <thread>

using namespace town_test;

int main(){
  auto game=std::make_unique<std::array<Session,3>>();
  auto& [host,a,b]=*game;
  check(host.host(0,true),"open host");
  host.settings.slots[1].seat=Seat::Open;
  host.settings.slots[3].seat=Seat::Normal;
  const auto address="127.0.0.1:"+std::to_string(host.port());
  auto wait=[&](auto done){
    auto end=std::chrono::steady_clock::now()+std::chrono::seconds(6);
    while(!done()){
      host.update(0);a.update(0);b.update(0);
      check(std::chrono::steady_clock::now()<end,"clock ballot timed out");
      std::this_thread::yield();
    }
  };
  for(auto* guest:{&a,&b}){
    check(guest->join(address,guest==&a?"A":"B",Faction::Rome),"join host");
    wait([&]{return guest->mode==Mode::Guest;});
    auto seat=guest->settings.slots[guest->local];
    seat.ready=true;
    guest->ready(seat);
    wait([&]{return host.settings.slots[guest->local].ready;});
  }
  check(host.start()&&host.rate(4),"start accelerated game");
  wait([&]{return a.verified&&b.verified&&a.speed==4&&b.speed==4;});
  int id=a.ledger()->adults.front().id;
  a.command({Verb::Possess,0,id});
  for(int i=0;i<6&&!a.ledger()->control.resident;i++){
    host.update(.01251);
    wait([&]{return a.world->tick==host.world->tick;});
  }
  check(a.ledger()->control.resident==id&&host.speed==4&&a.speed==4,"possession must not slow LAN");
  a.requestNormal();
  wait([&]{return b.ballot.pending()&&a.ballot.pending();});
  check(b.ballot.voters==7&&b.ballot.yes==2&&b.ballot.needs(0),"human electorate");
  host.voteNormal(true);
  wait([&]{return b.ballot.yes==3;});
  check(host.speed==4,"majority is insufficient");
  b.voteNormal(false);
  wait([&]{return !b.ballot.pending()&&!a.ballot.pending();});
  check(b.speed==4&&host.speed==4,"veto");
  host.pause(true);
  host.requestNormal();
  wait([&]{return a.ballot.pending()&&b.ballot.pending();});
  const auto first=a.ballot.serial;
  a.voteNormal(true);
  a.voteNormal(true);
  wait([&]{return b.ballot.yes==3;});
  host.update(21);
  wait([&]{return !b.ballot.pending()&&!a.ballot.pending();});
  check(host.speed==4&&host.paused,"timeout in real time under pause");
  b.requestNormal();
  wait([&]{return a.ballot.pending()&&b.ballot.pending();});
  check(first!=a.ballot.serial,"fresh ballot");
  host.voteNormal(true);
  a.voteNormal(true);
  wait([&]{return !a.ballot.pending()&&!b.ballot.pending()&&a.speed==1&&b.speed==1;});
  check(host.speed==1&&host.paused&&a.paused,"unanimous without unpausing");
  host.rate(4);host.requestNormal();
  wait([&]{return a.ballot.pending();});
  b.leave();
  wait([&]{return !a.ballot.pending()&&!host.ballot.pending();});
  check(host.speed==4,"disconnect does not count as approval");
  std::puts("Clock votes verified with one host, two guests and an AI town.");
}
