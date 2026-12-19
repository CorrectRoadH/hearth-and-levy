#pragma once
#include "ledger.hpp"

namespace battle::rts {
// Only an authoritative Session owns a Community. Guests receive a private
// ledger and the currently visible part of the world.
class Community {
public:
  static constexpr int day=120*tickRate;
  static int hour(int tick){return (6+24*(tick%day)/day)%24;}
  static void found(World&);
  explicit Community(World&);
  std::string request(int player,const Command&);
  void step();
  void disconnect(int player);
  const TownView& view(int player)const{return towns[player];}
  const Exchange& exchange()const{return post;}

private:
  friend class World;
  World& w;
  std::array<TownView,players> towns;
  Exchange post;
  std::array<Controller,players> controllers{};
  std::string control(int player,const Command&);
  void relinquish(int player);
  void driveResident(Object&);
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
  bool accept(Resident&,Object&,Job,int site,bool personal=false,int customer=0);
  void finishStation(Resident&,Object&);
  void demobilise(Resident&,Object&);
  void leave(Object&);
  void removeDead(int,TownView&);

  void schedule(int,TownView&);
  void watch(int,TownView&);
  void patrol(TownView&,Resident&,Object&);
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
  Kind nextProject(int,const TownView&)const;
  int plannedSite(int,TownView&,Kind);
  bool outing(Resident&,Object&,bool roam);
  int wildSource(int player,Point,Job,int maxRange)const;

  void equip(TownView&,Resident&,Object&);
  void clothingNeeds(int,TownView&);
  bool prepare(Resident&,Object&,Job,int,Agreement&);
  void startCraft(Resident&,Object&);
  void endCraft(Resident&,Object&,bool);
  void shear(Resident&,Object&);
  void flock();
  Resource seedFor(const TownView&,const Field&)const;
  Resource cookFrom(const TownView&)const;
  bool prepareFood(Object&,Job,int,Agreement&);
  void sow(Resident&,Object&);
  void endFood(Resident&,Object&,bool);
  void growCrops();
  void breed(int,Point,int age);
  void prices(int,TownView&,Kind);
  void marketDay(int,TownView&);
  std::string houseRule(int,const Command&);
  void beginVisit(Resident&,Object&,Visit);
  void feed(int,TownView&);
  bool commission(Resident&,Object&);
  void listings();
  void withdraw(int player);
  void unlock(const Agreement&);
  std::string marketOrder(int,const Command&);
  std::string tradeOffice(int,const Command&);
  TradeRequest guidedTrade(int player,const TownView&,int purse)const;
  bool dispatch(Resident&,Object&,int market);
  bool launchCart(Resident&,Object&,int market);
  TradeRequest shipment(int,const TownView&)const;
};
} // namespace battle::rts
