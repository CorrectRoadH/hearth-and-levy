#pragma once
#include "rts/world.hpp"
#include "life.hpp"
#include "conflict.hpp"
#include "errand.hpp"
#include "leadership.hpp"
#include "scouts.hpp"
#include "borders.hpp"
#include <deque>

namespace battle::rts {

enum class Job : uint8_t { Auto, Build, Food, Timber, Stone, Ore, Smith, Watch, Trade, Archer, Shepherd, Weave, Tan, Tailor, Sow, Cook, Fish, Explore, Count };
constexpr int bowTimber = 6;
enum class Pact : uint8_t { None, Personal, Wage, Service, Household, Count };
enum class Charter : uint8_t { Reciprocal, Wages, Commons, Count };
enum class Delivery : uint8_t { Work, Returning, Export, Import, Count };
enum class Entry : uint8_t {
  Hired, Service, Personal, Gathered, Stored, Wages, Rations, Refunded, Purchased, Sold, Barter,
  Built, Repaired, Forged, Equipped, Returned, Exported, Imported, Lost, Inherited, Scouted, Commissioned, Supplied, Listed, Withdrawn, Dispatched, Consumed, Materials, Sheared, Woven, Dyed, Tanned, Tailored, Ordered, Lamb, HideCured, Reused, Sown, Ripened, Cooked, Allocated, StoredAtHome, WithdrawnAtHome, Swapped, Salvaged, MarketTax, MarchSupplies, Plundered, Recovered, PeaceTerms, TermsRefund, PostedPay, ReturnedPay, BonusPaid, TreasuryTax, CivicFine, CivicReward, CivicDuty, CivicRefusal, CivicPardon, Donated, Studied, Pardoned, Repaid, Exiled, Theft, Debt, Met, TravelPurchase, Departed, Arrived, MarchCredit, Launched, Landed, Shaped, Count
};
std::string_view name(Job);
std::string_view name(Pact);
std::string_view name(Charter);
std::string_view name(Entry);

constexpr Resource goods[]{Resource::Food,Resource::Wood,Resource::Stone,Resource::Ore,Resource::Sword,
  Resource::Wool,Resource::Cloth,Resource::Hide,Resource::Leather,Resource::Dye,Resource::Wheat,Resource::Barley,Resource::Peas,
  Resource::WarSpear,Resource::Bow,Resource::Shield,Resource::HideCoat,Resource::Gambeson,Resource::Mail,Resource::Plate,Resource::Fish,
  Resource::Stick,Resource::Pebble};
static_assert(std::size(goods)+1==int(Resource::Hat));
inline bool jobAllowed(Job job,uint32_t seed){
  if(job!=Job::Watch&&job!=Job::Archer)return true;
  auto body=people::bodyFor(seed);
  return people::canWearArmour(body)&&(job!=Job::Archer||people::canUseTwoHandedWeapon(body));
}
constexpr bool textileJob(Job j){return j>=Job::Shepherd&&j<=Job::Tailor;}
constexpr Resource garment(people::Slot item){return Resource(int(Resource::Hat)+int(item));}
constexpr bool merchandise(Resource g){return g<Resource::Hat&&g!=Resource::Gold;}
constexpr Resource material(Kind k){return k==Kind::Ore ? Resource::Ore : yields(k);}
constexpr Job gathering(Resource g){
  if(crop(g))return Job::Food;
  switch(g){
    case Resource::Food:return Job::Food;
    case Resource::Wood:return Job::Timber;
    case Resource::Stone:return Job::Stone;
    case Resource::Ore:return Job::Ore;
    default:return Job::Auto;
  }
}
constexpr bool production(Job j){return textileJob(j)||j==Job::Sow||j==Job::Cook;}
constexpr bool harvest(Job j){return j>=Job::Food && j<=Job::Ore;}

// Use named goods for every transfer, including ore and finished armour.
// A personal bag never contains coins. Money is held in the family purse.
struct Inventory {
  std::array<int,int(Resource::Count)> amounts{};
  int &operator[](Resource g){return amounts[int(g)];}
  int operator[](Resource g)const{return amounts[int(g)];}
  bool operator==(const Inventory&)const=default;
};
enum class Allocation : uint8_t {
  Grant, ProvisionHome, Deposit, Withdraw, Sell, Buy, StockPantry, Change, Fitting, Restock, Neighbour, Borrow, Repay, BuyHome, Discharge, Count
};
struct HouseChest {
  int house=0,family=0;
  Inventory stock;
  int used()const{int n=0;for(auto g:goods)n+=stock[g];return n;}
  bool operator==(const HouseChest&)const=default;
};
struct Item {
  people::Style style;
  int serial=0,condition=100,maker=0;
  bool operator==(const Item&)const=default;
};
struct Visit {
  Allocation action=Allocation::Count;
  int house=0, destination=0, due=0, insideSince=-1;
  Resource good=Resource::Food;
  int quantity=0, payment=0;
  people::Slot slot=people::Slot::Count;
  Item garment;
  int buyer=0; // Stable family paying another household to deliver.
  int levy=0; // Included in the gross sale price, fixed when goods are reserved.
  bool automatic=false,returning=false,individual=false;
  bool carrying()const{return returning||action==Allocation::Sell||action==Allocation::Deposit||action==Allocation::Neighbour;}
  bool active()const{return action!=Allocation::Count;}
  bool changing()const{return action==Allocation::Change||action==Allocation::Fitting;}
  bool atHome()const{return destination==house;}
  bool reservesRoom()const{return action==Allocation::BuyHome||action==Allocation::ProvisionHome||action==Allocation::Deposit||
                                   action==Allocation::Withdraw||action==Allocation::StockPantry;}
  bool operator==(const Visit&)const=default;
};
std::string_view name(Allocation);
struct Request {
  people::Slot slot=people::Slot::Count;
  people::Style style;
  bool active()const{return slot!=people::Slot::Count;}
  bool operator==(const Request&)const=default;
};
struct Fabrication {
  // Raw materials are held outside spendable stores for the shift.
  Inventory inputs;
  int animal=0,wearer=0,customer=0,price=0;
  Request item;
  bool operator==(const Fabrication&)const=default;
};
struct Tailoring {
  Inventory stock;
  Inventory materials;
  std::array<int,people::garmentCount> demand{};
  std::array<int,2> customers{};
  std::array<int,int(people::Quality::Count)> tiers{};
  int made=0,shorn=0,births=0,nextItem=1;
  bool operator==(const Tailoring&)const=default;
};
enum class HouseRule : uint8_t { Meals, Fuel, Savings, Trade, Count };
enum class Shopping : uint8_t { Open, BuyOnly, Closed, Count };
struct HousePolicy {
  int meals=4, fuel=1, savings=4;
  Shopping trade=Shopping::Open;
  bool valid() const {
    return meals>=1&&meals<=4&&fuel>=0&&fuel<=3&&savings>=0&&savings<=20&&trade<Shopping::Count;
  }
  bool operator==(const HousePolicy&)const=default;
};
// Stock at home is spendable. Reservations and goods still on the road
// count towards the next shopping list, never towards today's consumption.
struct Provision {
  int stored=0,incoming=0,personal=0,goal=0;
  int need() const { return std::max(0,goal-stored-incoming); }
  int shortage() const { return std::max(0,need()-personal); }
};
struct HouseholdStock {
  int people=0, held=0;
  Provision meals,fuel;
  Provision& forGood(Resource g){return g==Resource::Food?meals:fuel;}
};
struct Family {
  int house=0, coins=18, pantry=5, memory=0, hunger=0, births=0;
  std::vector<Child> children;
  int id=0; // Stable across family compaction and house destruction.
  int firewood=0, held=0, clothingHeld=0, cold=0;
  HousePolicy policy;
  Allegiance civic;
  // Escrow is already outside the purse. Protect savings and the next
  // meal before a fine or wage tax is collected.
  int spareCoins(int people,int mealPrice)const{
    return std::max(0,coins-policy.savings-std::max(0,people-pantry)*mealPrice);
  }
  std::array<uint8_t,warGoods.size()> grievance{};
  // Keep a spare of each fit and kind. A shirt cannot occupy another
  // fit's bin or become a different cut by moving between households.
  std::array<Item,people::garmentCount*2> spares{};
  Item& spare(people::Slot slot,people::Body fit){
    return spares[int(slot)+people::garmentCount*int(fit)];
  }
  void store(people::Slot slot,const Item& item){
    if(!item.serial||item.condition<15)return;
    auto& bin=spare(slot,item.style.fit);
    if(!bin.serial||bin.condition<item.condition)bin=item;
  }
  Inventory inheritance;
  bool operator==(const Family&)const=default;
};
// The three places in a loadout are independent. Mixed public and private
// ownership survives training cancellation, switching roles and discharge.
struct EquipmentIssue {
  Arms pieces{};
  uint8_t borrowed=0;
  static constexpr uint8_t hand=1,body=2,offhand=4;
  static constexpr uint8_t slot(Resource g){return weapon(g)?hand:protective(g)?body:offhand;}
  bool loan(Resource g)const{return pieces.has(g)&&(borrowed&slot(g));}
  bool ownsWeapon()const{return pieces.weapon!=Resource::Count&&!(borrowed&hand);}
  bool valid()const{
    return pieces.valid()&&borrowed<8&&(!(borrowed&hand)||(pieces.weapon!=Resource::Count&&!improvised(pieces.weapon)))&&
      (!(borrowed&body)||pieces.coat!=Resource::Count)&&(!(borrowed&offhand)||pieces.shield);
  }
  bool operator==(const EquipmentIssue&)const=default;
};
struct Agreement {
  Pact pact=Pact::None;
  Delivery stage=Delivery::Work;
  int ticket=0,begin=0,due=0,quota=0,progress=0;
  int coins=0, meals=0; // Locked at acceptance and removed from spendable stock.
  Resource good=Resource::Food;
  int wood=0,ore=0;
  int premium=0; // Promised leadership reward, reserved alongside normal wages.
  bool conscripted=false;
  bool share=false; // Payment from a successful emergency harvest, planting or cooked batch.
  EquipmentIssue issue;
  bool training()const{return issue.pieces.weapon!=Resource::Count;}
  int price=0; // Fixed at dispatch for either direction of foreign trade.
  Fabrication craft;
  int client=0; // Stable ID of a private customer, independent of house and family indices.
  int partner=-1; // A town offering a shipment, or the neutral trading post.
  bool active()const{return pact!=Pact::None;}
  bool personal()const{return pact==Pact::Personal;}
  bool publicWork()const{return pact==Pact::Wage||pact==Pact::Service;}
  bool operator==(const Agreement&)const=default;
};
enum class Duty : uint8_t { None, Patrol, Respond, Shelter, Field, Expedition, Count };
enum class WatchRule : uint8_t { Guards, Archers, Protect, Count };
struct WatchOrders {
  int guards=0,archers=0,focus=0;
  int contact=-1,hostiles=0;
  Point lastSeen{};
  bool alert(int tick) const {return contact>=0&&tick-contact<tickRate*12;}
  bool operator==(const WatchOrders&)const=default;
};
struct WatchStrength {
  int serving=0,training=0,target=0;
  int vacancies()const{return std::max(0,target-serving-training);}
};
struct WatchReport {
  WatchStrength guards,archers;
  int eligible=0,patrols=0,responders=0,field=0,sheltered=0;
  int payroll=0,overdue=0;
  int soldiers()const{return guards.serving+archers.serving;}
  int vacancies()const{return guards.vacancies()+archers.vacancies();}
  int bowReserve(int requested,int available)const{
    int openings=std::max(0,requested-archers.serving-archers.training);
    return bowTimber*std::min(std::max(0,openings-available),eligible);
  }
};
bool sentrySite(Kind);
std::string_view name(Duty);
struct Posting {
  Duty duty=Duty::None;
  int site=0,until=0;
  int spoils=0; // Public cargo carried by this soldier until reaching a friendly store.
  bool operator==(const Posting&)const=default;
};
struct Resident {
  int id=0,family=0;
  Job job=Job::Auto,choice=Job::Auto;
  int workplace=0, since=0, manualUntil=0;
  FieldRole fieldRole=FieldRole::None; // Requested role. Object::kind stays physical during training.
  bool equipping=false, directed=false;
  Inventory possessions;
  Visit visit;
  LifeSkills skills;
  std::array<int,2> parents{};
  int born=-1;
  Agreement agreement;
  int deliverySince=-1, tradeAfter=0; // Time to use a grant or inheritance before offering surplus.
  int freeUntil=0,services=0, outings=0, lastOuting=-1;
  Job preference=Job::Auto;
  Posting post;
  int nextPay=0,unpaidSince=0,marchOwed=0;
  EquipmentIssue equipped;
  int pocket=0; // Individual savings, separate from the household purse.
  int offences=0,debt=0,deadline=0;
  TravelPlan trip;
  int wayfarerUntil=0;
  bool privateWeapon()const{return equipped.ownsWeapon();}
  std::array<Item,people::garmentCount> clothes{};
  Request preferenceOrder,want;
  int fitting=0; // Ticket of the tailor working on this order.
  int budget=0,commissionLimit=0;
  int earned=0,credit=0; // Carry fractions of wages over partial shifts.
  bool operator==(const Resident&)const=default;
};
struct Statement {
  int tick=0,ticket=0,resident=0,family=0;
  Entry reason=Entry::Stored;
  Resource good=Resource::Food;
  int quantity=0,coins=0,otherFamily=0;
  bool operator==(const Statement&)const=default;
};
struct Offer {
  Resource good=Resource::Food;
  int serial=0,market=0,quantity=0,price=0;
  bool operator==(const Offer&)const=default;
};
struct TradeRequest {
  Resource good=Resource::Food;
  int quantity=0;
  bool buy=false;
  int partner=-1,serial=0;
  bool operator==(const TradeRequest&)const=default;
};
// Only visible in the operator's private view at an attended counter. The
// exchange's inventory and the town's future building plans stay on the host.
struct CounterQuote {
  int site=0;
  Resource crop=Resource::Count;
  bool timber=false;
  Resource freight=Resource::Count;
  int quantity=0;
  bool buy=false;
  struct Line { int buy=0,buyPrice=0,sell=0,sellPrice=0; };
  std::array<Line,int(Resource::Hat)> lines{};
};
enum class TradePolicy : uint8_t { Economy, Tax, Defence, Count };
enum class TradeOrder : uint8_t { Appoint, Domestic, Foreign, Count };
struct TradeOffice {
  int resident=0;
  TradePolicy domestic=TradePolicy::Economy,foreign=TradePolicy::Economy;
  // Cumulative amounts from settled transactions. No balance is held here.
  int collected=0,spent=0,receipts=0;
  bool atHome(TradePolicy p)const{return resident&&domestic==p;}
  bool abroad(TradePolicy p)const{return resident&&foreign==p;}
  int tax(Resource g,int gross)const{
    if(!atHome(TradePolicy::Tax)||g==Resource::Food||ingredient(g)||gross<5)return 0;
    return std::max(1,gross/10);
  }
  bool operator==(const TradeOffice&)const=default;
};
struct MarketBook {
  TradeOffice office;
  Inventory goal{{48,110,40,12,16,2,0,0,0,0,0,4,4,4}}; // Gold is the treasury buffer.
  Inventory wanted,offered,price,postBuy,postSell,household;
  std::array<Offer,players> listings{};
  int nextOffer=1;
  bool automatic=true,open=false;
  TradeRequest request;
  bool operator==(const MarketBook&)const=default;
};
// A finite trading partner shared by all players. Locked goods and money sit
// outside available balances until the cart arrives or the agreement ends.
struct Exchange {
  Inventory stock{{160,160,120,4800,72,12,48,36,16,28,16,60,60,48,10,8,10,9,8,5,3,32,0,0}};
  int quote(Resource good,bool buying)const;
};
struct Proposal {
  Kind kind=Kind::Count;
  Point site{};
  // The stone course in the mesh is 1.846 units wide. A slight overlap
  // closes joints at oblique angles and on sloping terrain.
  static constexpr float spacing=1.84f;
  static constexpr int maximum=16;
  Point along{1,0};
  int sections=1;
  Point at(int i) const {return site+along*(spacing*i);}
  int wood()const{return spec(kind).cost[1]*sections;}
  int stone()const{return spec(kind).cost[2]*sections;}
  Stock cost()const{
    auto bill=spec(kind).cost;
    for(auto& amount:bill)amount*=sections;
    return bill;
  }
  bool operator==(const Proposal&)const=default;
};
struct ShiftPay {
  int coins=0,meals=0;
  bool share=false;
  bool funded()const{return coins||meals||share;}
};
// A seat retains its identity even if its actor changes allegiance.
// Only the seat controlling this life receives the camp's accounts.
struct HeroState {
  int resident=0, camp=0, followers=0, wood=0, food=0, gold=0;
  HeroOrder order=HeroOrder::Follow;
  Point destination{};
  bool outlaw=false;
  bool operator==(const HeroState&)const=default;
};
struct TownView {
  HeroState hero;
  Control control;
  CounterQuote counter;
  std::vector<Proposal> plans;
  static constexpr int planLimit=6;
  bool reserved(Kind k,Point p) const;
  Proposal wallLine(const World&,int player,Point start,Point finish,Kind material=Kind::Wall)const;
  Proposal gateSite(const World&,int player,Point near)const;
  std::vector<HouseChest> homes;
  int reservedSpace(int house)const;
  std::vector<HouseholdStock> provisions(const World&)const;
  const HouseChest* chest(int house)const;
  HouseChest* chest(int house);
  std::vector<Family> families;
  std::vector<Resident> adults;
  std::array<int,int(Job::Count)> bonus{};
  Inventory armoury;
  int foodPrice=1,births=0,adultsGrown=0,enlisted=0,raidTick=-1;
  int heldCoins=0,heldMeals=0;
  int nextFamily=1,nextTicket=1;
  Charter charter=Charter::Reciprocal;
  ShiftPay shiftPay(const Resident&,Job,int gold,int meals)const;
  WatchOrders watch;
  ScoutReport survey{};
  std::array<Border,players> borders{};
  WarCouncil war;
  Errand errand;
  Leadership leader;
  int hungryHomes()const{
    return int(std::ranges::count_if(families,[](auto& f){return f.hunger>=2&&!f.pantry;}));
  }
  bool famine()const{
    return war.demand[warIndex(Resource::Food)].majority(int(families.size()))&&
           hungryHomes()*2>int(families.size());
  }
  bool canExile(const Resident&,int tick)const;
  bool committed(const Resident& r) const {
    return r.post.spoils || (war.stage==WarStage::Collect && r.post.duty==Duty::Expedition);
  }
  WatchReport watchReport(const World&,int player)const;
  bool emergencyDrill(const World&,int player)const;
  MarketBook market;
  Tailoring textiles;
  Inventory granary;
  int sowings=0,harvests=0,mealsCooked=0;
  std::deque<Statement> history;
  static constexpr int historyLimit=32;
  int balance(const Realm&,Resource)const;
  int& balance(Realm&,Resource);
  const Resident* find(int id)const;
  Resident* find(int id){return const_cast<Resident*>(static_cast<const TownView&>(*this).find(id));}
  const Family* household(int id)const;
  void pay(Resident&,int coins);
  void log(int tick,const Resident&,Entry,Resource,int quantity,int coins=0,int otherFamily=0);
  void record(int tick,Entry reason,Resource good,int quantity,int coins=0);
};

struct CropInfo { int seconds,yield,meals; };
CropInfo cropInfo(Resource);
struct MealRecipe { int measures,meals,seed; };
MealRecipe mealRecipe(Resource,bool timber);
int mealYield(const Inventory& inputs);
int fishForMeals(int missing,int logs);
Inventory recipe(const Request&);
int priceOf(const TownView&,const Request&);
} // namespace battle::rts
