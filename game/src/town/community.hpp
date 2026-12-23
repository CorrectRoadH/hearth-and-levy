#pragma once
#include "ledger.hpp"
#include "ambitions.hpp"
#include "armoury.hpp"
#include "bandits.hpp"
#include "personal.hpp"
#include <memory>

namespace battle::rts {
// Only an authoritative Session owns a Community. Guests receive a private
// ledger and the currently visible part of the world.
class Community {
public:
  void spentStone(Object&);
  static constexpr int day=120*tickRate;
  static int hour(int tick){return (6+24*(tick%day)/day)%24;}
  static void found(World&);
  static bool errandEligible(const Resident&,const Object&,const Errand&);
  explicit Community(World&);
  static constexpr int musterTicks=12*day+24*tickRate;
  struct MusterOpening{
    std::array<Command,players> march;
    int departure=musterTicks-24*tickRate;
  };
  void stepMuster(MusterOpening&);
  void openMuster();
  std::string request(int player,const Command&);
  void step();
  void disconnect(int player);
  const TownView& view(int player)const{return camps[player]?*camps[player]:towns[player];}
  const Bandits& banditFactions()const{return bands;}
  const Exchange& exchange()const{return post;}
  uint64_t scoutDigest(uint64_t sum)const{
    for(const auto& run:scouts)sum=run.digest(sum);
    for(const auto& cycle:personalTime)sum=cycle.digest(sum);
    return bands.digest(sum);
  }

private:
  friend class World;
  World& w;
  std::array<TownView,players> towns;
  std::array<Ambitions,players> ambitions;
  std::array<ScoutRun,players> scouts{};
  std::array<PersonalTime,players> personalTime{};
  Bandits bands;
  std::array<std::unique_ptr<TownView>,players> camps;
  TownView& playerView(int player){return camps[player]?*camps[player]:towns[player];}
  static int seatOf(int owner){return bandit(owner)?owner-players:owner;}
  void beginHeroes();
  std::string applyOrder(int player,const Command&,bool opening);
  void refreshHeroes();
  std::string heroOrder(int player,const Command&);
  void depart(int player,Resident&);
  void outlawHands(Object&,Controller&,bool work);
  void directBand(int player,Bandits::Band&,Bandits::Outlaw&,int index);
  std::optional<Point> campSite(const Object&,Point)const;
  void outlaw(Resident person);
  void banditTurn();
  void outlawLoot(Object&,Object&);
  void outlawWork(Object&);
  void scoutTown(int player,TownView&);
  std::string ordnance(int player,const Command&);
  std::string study(int player,const Command&);
  void improve(int player,TownView&);
  std::array<uint32_t,players> learnt{};
  void gatherAtFlag(Object&);
  std::string fieldOrder(int player,const Command&);
  std::array<std::vector<int>,players> machines;
  std::string fitRam(int player,const Command&);
  void siegeWork(int player);
  void releaseCrew(int player,int station);
  bool besieging(int player)const;
  bool savesForRam(int player,const TownView&)const;
  void saveUp(int player,TownView&);
  int ramOf(int player)const;
  bool orderRam(int player,std::vector<int>& available);
  void retireRam(int player);
  bool escortRam(int player,const std::vector<int>& party);
  void interruptDuty(TownView&,Resident&,Object&);
  void improvise(TownView&,Resident&,Object&);
  void fieldService(int player,TownView&);
  Exchange post;
  std::array<Controller,players> controllers{};
  std::string control(int player,const Command&);
  std::string counter(int player,const Command&);
  bool attended(const Resident&,const Object&,int site)const;
  CounterQuote quote(const TownView&,const Resident&,const Object&,int site)const;
  void refreshCounter(int player);
  Resource kitchen(int player,const TownView&,bool& timber)const;
  void relinquish(int player);
  void driveResident(Object&);
  void retaliate(Object&,const Object&);
  void operate(Resident&,Object&,bool personal);
  void fight(Object&,Controller&);
  int defend(Object& victim,Object& striker,int damage,bool projectile,Point release);
  void feedback(Object&,Result);
  void shoot(Object&,int draw);
  int nextSheep=1;

  // Per-tick economic actions enter through World::unit. Work can only be
  // performed against an existing agreement, including a personal outing.
  void work(Object&);
  void gather(Resident&,Object&);
  void construct(Resident&,Object&);
  void trade(Resident&,Object&);
  void deliver(Resident&,Object&);
  void returnLoad(Resident&,Object&);
  void cancel(Resident&,Object&,bool lost=false);
  void settle(Resident&,Object&,bool success);
  // Scratch storage for a single town's scheduling pass. Already carried
  // goods and other towns' contracts are never counted as uncut claims.
  struct HarvestClaims {
    explicit HarvestClaims(size_t count):uncut(count){}
    std::vector<int> uncut;
    int available(const Object& site)const{return std::max(0,site.amount-uncut[site.id]);}
    void record(const Resident&,const Object&,int sign=1);
  };
  bool personalTurn(TownView&,Resident&,Object&,HarvestClaims&);
  bool accept(Resident&,Object&,Job,int site,bool personal=false,int customer=0,const HarvestClaims* claims=nullptr);
  void finishStation(Resident&,Object&);
  void demobilise(Resident&,Object&);
  int dischargeSite(const Object&)const;
  void beginDischarge(Resident&,Object&,int site);
  void leave(Object&);
  void removeDead(int,TownView&);
  void compactHouseholds(TownView&);
  void borders();
  std::string fishery(int player,const Command&);
  void sail();
  void settleFleet(int player);
  void sendHome(Skiff&);
  void beach(Skiff&);
  bool fitOut(int player,int port);
  void net(Skiff&);
  int landing(int player,Point near)const;
  void contractBoat(Resident&,Object&);
  void dispatchBoat(Resident&,Object&);
  void redirectBoat(int id,const Command&);
  void pact(int player,int other,bool yes);
  std::string relations(int,const Command&);
  void foreignMarket(int,Resident&,Object&);
  bool migrate(int,Resident&,Object&);
  void casework(int player,TownView&);
  std::string justice(int player,const Command&);
  void settleLosses(int player);
  void clearPost(TownView&,Resident&);

  void schedule(int,TownView&);
  void watch(int,TownView&);
  void patrol(TownView&,Resident&,Object&);
  void takePost(Object&,const Object&,Point centre,int stop);
  void shelter(TownView&,Resident&,Object&,const Object*);
  void payWatch(TownView&,Resident&,Object&);
  std::string watchPlan(int,const Command&);
  void growFamilies(TownView&);
  void needs(int,TownView&);
  void housing(int,TownView&);
  void salvage(TownView&,Family&);
  std::string allocate(int,const Command&);
  void visit(Resident&,Object&);
  void finishVisit(Resident&,Object&,bool);
  bool suitable(int player,Kind,Point)const;
  int project(int player,Kind,Point);
  int wallSection(int player,const Proposal& line,int i);
  std::string fortify(int player,const Command&);
  void secureGates();
  // Only the host knows the intended line before foundations are funded.
  // Stable object IDs retain the position and heading of a breached bay.
  struct Outworks {
    int entrance=0;
    std::array<std::vector<int>,2> wings;
    std::array<int,2> towers{};
    int lastOrder=0;
    bool includes(int id)const{
      if(!id||!entrance)return false;
      if(id==entrance||id==towers[0]||id==towers[1])return true;
      for(const auto& wing:wings)if(std::ranges::find(wing,id)!=wing.end())return true;
      return false;
    }
  };
  std::array<Outworks,players> outworks;
  int raiseDefences(int player,const TownView&,Kind priority);
  Kind nextProject(int,const TownView&)const;
  int plannedSite(int,TownView&,Kind);
  bool outing(Resident&,Object&,bool roam,HarvestClaims&);
  int wildSource(int player,Point,Job,int maxRange,const HarvestClaims* claims=nullptr)const;

  void equip(TownView&,Resident&,Object&);
  void clothingNeeds(int,TownView&);
  bool prepare(Resident&,Object&,Job,int,Agreement&);
  void startCraft(Resident&,Object&);
  void endCraft(Resident&,Object&,bool);
  void shear(Resident&,Object&);
  void flock();
  Resource seedFor(const TownView&,const Field&)const;
  int fieldReserve(int player,const TownView&)const;
  Resource cookFrom(const TownView&,bool timber)const;
  bool prepareFood(Object&,Job,int,Agreement&);
  void sow(Resident&,Object&);
  void endFood(Resident&,Object&,bool);
  void paySower(Object&);
  void growCrops();
  struct Stool {
    int tree, mature;
    static bool overlaps(const Object& stand,Point centre,float radius){
      return (stand.p-centre).sq()<sq(stand.radius()+radius+.36f);
    }
  };
  std::vector<Stool> coppice;
  void growTimber();
  void breed(int,Point,int age);
  Inventory prices(int,TownView&,Kind,Inventory* publicSale=nullptr);
  TradeRequest relief(int player,const TownView&,int cash=-1)const;
  TradeRequest grainRelief(int player,const TownView&,int purse)const;
  TradeRequest purchase(int player,const TownView&,Resource,int need,int purse,int minimum=1)const;
  void deliberate(int player,TownView&,Kind project,const Inventory& arriving);
  void campaign(int player,TownView&);
  std::string warOrder(int player,const Command&);
  void recall(int player, WarOutcome);
  void endWar(int player);
  std::string settleTerms(int defender,int attacker,int tick);
  void considerTerms(int player);
  void collectTerms(int player,const std::vector<int>& party);
  void releaseTerms(int player);

  void govern(int player);
  void reviewBudget(int player,bool setRate);
  void appoint(int player,int resident);
  void setGoal(int player);
  void pollFamilies(TownView&);
  void levy(int player);
  void countGoal(int player,TownGoal,int quantity);
  int influence(const Resident&,const Object&,Job,int workplace) const;
  bool callForWork(Resident&,Object&);
  void releasePremium(Resident&,Object&,bool success);
  std::string leaderOrder(int player,const Command&);
  void postErrand(int player);
  std::string errandOrder(int player,const Command&);
  void maintainErrand(int player);
  void finishErrand(int player,bool paid);
  void creditWork(const Resident&, const Object&, bool repair, int amount);
  void creditDelivery(const Resident&, const Object&);
  bool errandSite(int player, const Errand&) const;
  void escort(Resident&,Object&,const Object&);
  struct Assignment {
    int cartTicket=0, nearTicks=0, nextOffer=0;
    ErrandKind last=ErrandKind::None;
  };
  std::array<Assignment,players> assignments{};

  int visibleForces(int observer,int defendingTeam,Point centre,float radius) const;
  void observeStores(int player);
  void signExpedition(TownView&,Resident&,Object&);
  void finishExpedition(TownView&,Resident&,Object&);
  void muster(int player,const std::vector<int>&,Point);
  static bool atStore(const Object&,const Object&);
  const Object* observedStore(const WarCouncil&) const;
  void takeStores(int player,const std::vector<int>&);
  void stormHall(int player,const std::vector<int>&);
  bool breaking(int player)const;
  bool covets(int player,const TownView&) const;
  void keepWatch(int player,TownView&);
  void bringHome(int player);
  struct Report { Point p{}; Kind kind=Kind::Count; int owner=-1, seen=0, defenders=0; };
  struct Intelligence {
    std::vector<Report> stores;
    struct EmptyStore { Point last{}; int until=0, listing=0; };
    std::array<std::array<EmptyStore,warGoods.size()>,players> depleted{};
    int quoteAtDeparture=0;
    std::array<int,players> truceUntil{};
    int lostRival=-1, lostUntil=0, regroup=0;
    int route=0, nextScout=0, tradeSince=0, quietSince=0, holdingSince=0;
    int restUntil=0, coveted=-1; // Pause between a computer town's own wars, and the good it is after.
    int ramSince=0, usualGold=0, usualWood=0; // Stock goals to return to after saving for a ram.
    bool saving=false;
    bool storming=false;
  };
  std::array<Intelligence,players> reports;
  const Report* assault(int player,const TownView&)const;
  void marketDay(int,TownView&);
  std::string houseRule(int,const Command&);
  void beginVisit(Resident&,Object&,Visit);
  void feed(int,TownView&);
  bool commission(Resident&,Object&,HarvestClaims&);
  void listings();
  void offerSurplus(int player,TownView&);
  std::array<int,players> automaticOffer{};
  std::array<std::array<int,warGoods.size()>,players> stalledSince{};
  void withdraw(int player);
  void unlock(const Agreement&);
  std::string marketOrder(int,const Command&);
  std::string tradeOffice(int,const Command&);
  TradeRequest guidedTrade(int player,const TownView&,int purse)const;
  bool dispatch(Resident&,Object&,int market);
  bool launchCart(Resident&,Object&,int market);
  int tradePremium(int player,const Resident&)const;
  TradeRequest shipment(int,const TownView&,const Resident&,int premium=0)const;
};
} // namespace battle::rts
