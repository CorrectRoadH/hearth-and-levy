#include "rts/session.hpp"
#include "town/view.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace battle::rts;
using namespace std::chrono_literals;
namespace {
void check(bool ok, const char *why) {
  if (ok)
    return;
  std::fprintf(stderr, "Town multiplayer test failed: %s\n", why);
  std::exit(1);
}
void process(bool host, int port) {
  Session s;
  if (host) {
    check(s.host(port, true), "listen");
    s.settings.slots[1].seat = Seat::Open;
    std::printf("LISTENING %d\n", s.port());
    std::fflush(stdout);
  } else
    check(s.join("127.0.0.1:" + std::to_string(port), "Guest", Faction::Rome), "join");
  bool requested = false, ready = false,allocated=false,inside=false;
  int collector=0;
  battle::people::Style style;
  auto until = std::chrono::steady_clock::now() + 20s;
  while (std::chrono::steady_clock::now() < until) {
    s.update(host && s.world && s.world->tick < 600 ? .05 : 0.);
    check(s.online(), "lost connection");
    if (host && !s.world && s.settings.slots[1].seat == Seat::Human && s.settings.slots[1].ready)
      check(s.start(), "town start");
    if (!host && !ready && s.mode == Mode::Guest) {
      auto profile = s.settings.slots[s.local];
      profile.ready = true;
      s.ready(profile);
      ready = true;
    }
    if (s.ledger() && !s.ledger()->adults.empty()) {
      if (!requested) {
        int resident=s.ledger()->adults.front().id;
        s.command({Verb::TimeOff, int(host?Job::Timber:Job::Stone),0,{},{resident}});
        s.command({Verb::Charter,int(host?Charter::Commons:Charter::Wages)});
        s.command({Verb::Reserve,int(Resource::Wood),host?120:170});
        s.command({Verb::TradePolicy,0});
        s.command({Verb::TradeOffice,int(TradeOrder::Appoint),s.ledger()->adults[3].id});
        s.command({Verb::TradeOffice,int(TradeOrder::Domestic),int(host?TradePolicy::Tax:TradePolicy::Economy)});
        s.command({Verb::TradeOffice,int(TradeOrder::Foreign),int(host?TradePolicy::Defence:TradePolicy::Tax)});
        auto& customer=s.ledger()->adults.back();
        style={battle::people::Quality::Fine,battle::people::Pattern::Embroidery,
          host?battle::people::Dye::Madder:battle::people::Dye::Sage,2,
          battle::people::bodyFor(s.world->personSeed(customer.id))};
        s.command({Verb::Commission,int(battle::people::Slot::Shirt),0,{},{customer.id},false,0,style});
        s.command({Verb::Pledge, int(Job::Ore), host ? 2 : 4});
        s.command({Verb::Train, int(Kind::Worker), 0, {}, {s.world->sides[s.local].base}});
        requested = true;
      }
      if(!allocated&&s.world->tick>=170&&s.world->count(s.local,Kind::Town)){
        auto& r=s.ledger()->adults[1];
        collector=r.id;
        auto home=s.ledger()->families[r.family].house;
        s.command({Verb::Allocate,int(Resource::Hide),int(Allocation::Grant),{},{r.id,home},false,1});
        allocated=true;
      }
      if(allocated&&s.world->objects[collector].inside==s.world->sides[s.local].base)inside=true;
      if (s.world->tick == 600) {
        check(s.ledger()->adults.back().preferenceOrder==Request{battle::people::Slot::Shirt,style},
          "garment preference did not reach the host or guest");
        check(allocated&&inside&&s.ledger()->find(collector)->possessions[Resource::Hide]==1&&
          s.ledger()->textiles.stock[Resource::Hide]==1,"private allocation at town centre");
        auto& r=s.ledger()->adults.front();
        check(r.outings>=1&&r.possessions[host?Resource::Wood:Resource::Stone]>0,"private foraging");
        check(!r.earned&&!s.ledger()->market.automatic&&!s.ledger()->history.empty(),"unpaid free time and private journal");
        auto& office=s.ledger()->market.office;
        check(office.resident==s.ledger()->adults[3].id&&office.domestic==(host?TradePolicy::Tax:TradePolicy::Economy)&&
              office.foreign==(host?TradePolicy::Defence:TradePolicy::Tax),"trade policy isolation");
        check(s.ledger()->charter==(host?Charter::Commons:Charter::Wages),"private charter");
        check(s.ledger()->market.goal[Resource::Wood]==(host?120:170),"private demand");
        int wages=0,meals=0;
        for(auto& resident:s.ledger()->adults)if(resident.agreement.publicWork()){
          wages+=resident.agreement.coins;meals+=resident.agreement.meals;
        }
        check(wages==s.ledger()->heldCoins&&meals==s.ledger()->heldMeals,"escrow mismatch");
        check(s.ledger()->bonus[int(Job::Ore)] == (host ? 2 : 4), "private bonus");
        check(s.ledger()->adults.size() == 8 && s.world->sides[s.local].trained == 0, "spawn bypass");
        check(s.world->count(s.local, Kind::Town) == 1, "construction");
        if (!host) {
          check(s.verified == 601, "missing snapshots");
          check(!s.world->sides[0].base && !s.world->count(0, Kind::Worker), "leaked rival");
        }
        std::printf("tick %d slot %d, %u received snapshots, %zu households, %zu adults\n", s.world->tick,
                    s.local, s.verified, s.ledger()->families.size(), s.ledger()->adults.size());
        std::printf("Own stock %d, charter %d, reserve %d, journal %zu, held %d coins %d meals\n",
          r.possessions[host?Resource::Wood:Resource::Stone],int(s.ledger()->charter),
          s.ledger()->market.goal[Resource::Wood],s.ledger()->history.size(),wages,meals);
        std::printf("Resident %d collected one hide inside the town centre, garment preference confirmed.\n",collector);
        if (host)
          std::this_thread::sleep_for(180ms);
        return;
      }
    }
    std::this_thread::sleep_for(2ms);
  }
  check(false, "timeout");
}
} // namespace
int main(int argc, char **argv) {
  if (argc > 2) {
    process(std::string_view(argv[1]) == "host", std::atoi(argv[2]));
    return 0;
  }
  Session host, guest;
  check(host.host(0, true), "listen");
  host.settings.slots[1].seat = Seat::Open;
  check(guest.join("127.0.0.1:" + std::to_string(host.port()), "Guest", Faction::Greek), "guest");
  auto pump = [&](int n) {
    while (n--) {
      host.update(0);
      guest.update(0);
      std::this_thread::sleep_for(1ms);
    }
  };
  pump(60);
  check(guest.mode == Mode::Guest, "lobby");
  auto me = guest.settings.slots[guest.local];
  me.ready = true;
  me.team=0; // A guest must not unilaterally take the host's shared vision.
  guest.ready(me);
  pump(45);
  check(host.settings.slots[1].team==1,"guest changed host-approved teams");
  check(host.start(), "ready");
  pump(65);
  check(guest.ledger() && guest.ledger()->adults.size() == 8, "initial view");
  int home = host.world->sides[0].base;
  check(!guest.world->valid(home), "unseen building");
  guest.update(120);
  check(guest.world->tick == 0, "guest advanced time");
  guest.command({Verb::Reserve,int(Resource::Wood),310});
  guest.command({Verb::Charter,int(Charter::Wages)});
  guest.command({Verb::TimeOff,int(Job::Timber),0,{},{guest.ledger()->adults.front().id}});
  guest.command({Verb::Pledge, int(Job::Food), 5});
  auto foreign=host.ledger()->adults[0].id;
  guest.command({Verb::Allocate,int(Resource::Hide),int(Allocation::Grant),{},{foreign,0},false,1});
  guest.command({Verb::Commission,0,0,{},{foreign},false,0,host.ledger()->adults.front().clothes[0].style});
  guest.command({Verb::Assign, int(Job::Watch), 0, {}, {host.ledger()->adults[0].id}});
  pump(30);
  host.update(.1);
  pump(50);
  check(guest.world->tick == host.world->tick, "tick mismatch");
  check(!host.ledger()->bonus[int(Job::Food)] && guest.ledger()->bonus[int(Job::Food)] == 5,
        "cross-player write");
  check(!host.ledger()->adults.front().preferenceOrder.active()&&host.ledger()->textiles.stock[Resource::Hide]==2,
        "foreign stock or clothing changed");
  check(host.ledger()->adults[0].choice == Job::Auto, "stolen resident");
  check(guest.status == "Choose your own residents.", "missing rejection");
  check(guest.ledger()->market.goal[Resource::Wood]==310&&host.ledger()->market.goal[Resource::Wood]==110,
        "cross-player reserve");
  check(guest.ledger()->adults.front().preference==Job::Timber,"guest personal command");
  host.pause(true);
  pump(20);
  host.update(4);
  guest.update(4);
  check(guest.world->tick == 2 && host.world->tick == 2, "pause");
  host.lobby();
  pump(20);
  check(!host.ledger() && !guest.ledger(), "stale town view");
  me=guest.settings.slots[guest.local];me.ready=true;guest.ready(me);
  pump(50);
  check(host.start(),"second town");pump(60);
  check(guest.ledger()&&guest.ledger()->market.goal[Resource::Wood]==110,"old balances in second match");
  guest.command({Verb::Reserve,int(Resource::Wood),400});pump(35);
  guest.leave();pump(35);host.update(.05);
  check(host.world->tick==1&&!host.world->sides[1].automated,"abandoned seat ran classic AI");
  host.update(12);
  check(host.world->count(1,Kind::Town)==1,"abandoned settlement stopped working");
}
