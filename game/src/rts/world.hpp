#pragma once
#include "navigation.hpp"
#include "direct.hpp"
#include <deque>
#include <optional>
#include <span>

namespace battle::rts {

// No pointers or UI state in the command stream. The host supplies the issuing
// slot and copies these inputs into one ordered batch for each simulation turn.
struct Command {
  Verb verb=Verb::Stop;
  int value=0, target=0;
  Point p{};
  std::vector<int> ids;
  bool append=false;
  int rate=0; // Optional per-unit price for a town's public offer.
  people::Style style{};
  int serial=0; // Stable garment or household ID shown to the client.
  Point end{}; // WallLine only. The host derives all intermediate sections.
};
struct Issued {int slot; Command cmd;};
struct Order {
  Task task=Task::Idle;
  int target=0;
  Point p{};
  bool raid=false; // Host order. An expedition advances on stores, engaging defenders along the way.
  bool sentry=false; // Assigned by the town watch. A patrol route is not a declaration of war.
  int8_t passage=-1; // Only for a host-authorised trip to collect agreed supplies.
  bool response=false; // A watch assignment can be withdrawn when peace terms are signed.
};
struct Product {
  Kind unit=Kind::Count;
  Tech upgrade=Tech::Count;
  int remaining=0;
  Stock cost() const{return unit==Kind::Count?tech(upgrade).cost:spec(unit).cost;}
  int time() const{return tickRate*(unit==Kind::Count?tech(upgrade).seconds:spec(unit).seconds);}
};
struct Field {
  Resource planted=Resource::Count,plan=Resource::Count;
  int sower=0,sown=0,ready=0,harvests=0;
  int shareResident=0,shareFamily=0; // Host-only claim on one crop unit at the first cut.
  bool empty()const{return planted==Resource::Count;}
  bool mature(int tick)const{return !empty()&&tick>=ready;}
  float growth(int tick)const{
    return empty()?0.f:std::clamp(float(tick-sown)/std::max(1,ready-sown),0.f,1.f);
  }
};
struct Object {
  int id=0,owner=-1;
  Kind kind=Kind::Worker;
  Point p{},prev{},velocity{};
  float angle=0,lastAngle=0;
  int hp=1,maxHp=1;
  int built=0,amount=0,inside=0;
  Field field;
  uint8_t housePlan=0;
  int doorway=0; // Positive on entry, negative while exiting. Host movement only.
  Point landing{};
  int killed=-1,hurt=-999,work=0,idle=0,stuck=0,mark=0;
  Order order{};
  std::vector<Order> pending;
  Route route;
  Point anchor{},rally{};
  int rallyId=0, source=0,home=0;
  bool hasRally=false;
  std::vector<Product> queue;
  std::vector<int> sheltered;
  uint32_t appearance=0; // Independent of the job, clothing and combat role.
  people::Outfit outfit; // Public appearance, without prices, wear or household information.
  Resource cargo=Resource::Food;
  int load=0;
  int tradePartner=-1; // Host-only safe conduct while on a contracted trade route.
  int travelBonus=0; // Host-only percent, set for scouting and trade.
  int enemy=0,swing=-1,delay=0,stagger=-100,parrying=-100;
  int pursuers=0; // Rebuilt from active targets before each managed combat tick.
  Strike strike=Strike::right;
  Stance stance=Stance::Auto;
  float lookPitch=0;
  int stanceSince=0;
  uint8_t preparation=0; // Wind-up ticks retained for the release and let-down poses.
  int endurance=drive::full, recover=0; // Host only, survives leaving and returning.
  bool controlled()const{return stance!=Stance::Auto;}
  void pose(Stance next,int tick){
    if(stance==next)return;
    preparation=stance==Stance::WindUp&&(striking(next)||next==Stance::LetDown)
        ? uint8_t(std::clamp(tick-stanceSince,0,kind==Kind::Bowman?drive::drawTicks:drive::heavyTicks)) : 0;
    stance=next;
    stanceSince=tick;
  }
  bool checked=false;
  int lost=0, kills=0;
  Point impact{};
  float gait=0;
  bool alive()const{return hp>0;}
  bool complete()const{return built>=spec(kind).seconds*tickRate*100;}
  float progress()const{return complete()?1.f:float(built)/(spec(kind).seconds*tickRate*100.f);}
  float radius()const{return spec(kind).radius;}
  bool active() const{return alive()&&!inside;}
  bool raisedWall()const{return kind==Kind::Wall&&progress()>.41f;}
  // Fields and bare foundations have no standing wall at shoulder height.
  bool lowTarget()const{
    return kind==Kind::Farm||kind==Kind::Pasture||(building(kind)&&!complete()&&progress()<=.41f);
  }
  bool idleWorker() const{return active()&&kind==Kind::Worker&&order.task==Task::Idle&&!enemy;}
};
struct Sheep {
  int id=0,owner=0,pen=0,born=0,fleece=0,next=0,shearer=0;
  Point p{},prev{},goal{};
  float facing=0,gait=0;
  Route path;
};
struct Realm {
  Stock stock{},collected{};
  int population=0,capacity=0,reserved=0;
  int base=0,defeated=-1,slain=0,earned=0,trips=0,raised=0,trained=0;
  int ore=0;
  int nextWave=0,wave=0,lastRaid=0,warning=-999;
  Point capital{},alarm{};
  uint32_t upgrades=0,pending=0;
  Formation formation=Formation::Line;
  bool automated=false;
  bool has(Tech t)const{return (upgrades&(1u<<int(t)))!=0;}
  bool canPay(Stock amount) const{
    for(int i=0;i<4;i++)if(stock[i]<amount[i])return false;
    return true;
  }
  void pay(Stock amount){for(int i=0;i<4;i++)stock[i]-=amount[i];}
  void refund(Stock amount,int percent=100){for(int i=0;i<4;i++)stock[i]+=amount[i]*percent/100;}
};
struct Missile {
  // Both the renderer and the host use the same vertical drop coefficient.
  static constexpr float gravity=9.81f;
  static float arc(float duration){return .5f*gravity*sq(duration);}
  static constexpr float towerHeight=4.87f;
  int owner,from,target,start,arrive,damage;
  Point a,b;
  bool tower;
  bool focused=false; // A deliberate target order, fixed at release on the host.
  bool low=false; // The visible launch path, independent of private target IDs.
  float draw=0, startHeight=0, endHeight=0; // A positive draw is a freely aimed arrow.
  void aimAtGroundPoint();
  float bowArc()const{return arc((arrive-start)*tickSeconds);}
  float bowHeight(float t)const{return startHeight+(endHeight-startHeight)*t+bowArc()*t*(1.f-t);}
};
struct EmbeddedArrow {
  static constexpr int life=12*tickRate;
  static constexpr int limit=512; // Shared with the guest's snapshot limit.
  int tick=0,surface=0;
  Point p{};
  float height=0,yaw=0,pitch=0;
};
struct Effect {
  enum Type { Wound, Fatal, Parry, Rubble, Profit, Construction, Dust, Ping } type;
  Point p,dir;
  int tick,player,value=0;
  uint32_t seed=0;
};
struct Vision {
  static constexpr int side=80;
  std::array<uint8_t,side*side> tiles{};
  static int cell(Point p){
    return std::clamp(int((p.x+edge)*.5f),0,side-1)+side*std::clamp(int((p.z+edge)*.5f),0,side-1);
  }
  void reveal(Point,float radius);
  uint8_t at(Point p) const{return tiles[cell(p)];}
};
struct Event {
  int tick,player;
  Point p;
  std::string text;
};
class Community;
class World {
 public:
  using Layout=void(*)(World&);
  explicit World(Settings settings,Layout layout=nullptr);
  std::string apply(int player,const Command& cmd);
  void step();
  void disconnect(int player);
  void rebuild();
  int spawn(Kind kind,int owner,Point p,bool finished=true);
  int nearest(int owner,Point p,Kind k,int skip=0)const;
  int nearestStore(int owner,Point p)const;
  bool visible(int player,const Object& o) const;
  bool nearTown(int player,Point p)const;
  uint32_t personSeed(int id) const{
    return id>0&&id<int(objects.size())&&objects[id].id==id?objects[id].appearance:config.seed+uint32_t(id);
  }
  bool allied(int a,int b)const{
    return a>=0 && b>=0 && config.slots[a].team==config.slots[b].team;
  }
  bool valid(int id)const{return id>0 && id<int(objects.size()) && objects[id].id==id && objects[id].alive();}
  bool enemy(int a,int b)const{return a>=0 && b>=0 && !allied(a,b);}
  bool safeConduct(int player,const Object& u)const{
    return (managed&&allied(player,u.order.passage))||
           (u.kind==Kind::Trader&&!u.controlled()&&allied(player,u.tradePartner));
  }
  bool canPlace(int player,Kind k,Point p,bool ai=false)const;
  int exchange(int resource,bool buying) const;
  int count(int player,Kind k,bool ready=true)const;
  int damage(const Object& u,const Object& enemy)const;
  int armour(const Object& u)const;
  float range(const Object& u)const;
  int caravanGold(int player,Point from,Point to)const;
  uint64_t digest()const;
  void notify(int player,std::string text,Point p);
  bool managed=false;
  Settings config;
  std::array<Realm,players> sides{};
  std::array<Vision,players> sight{};
  std::array<int,3> rates{62,71,88};
  std::deque<Object> objects{1}; // ID zero means no target, IDs are stable for the match.
  std::vector<int> actors,structures,sources,remains;
  std::vector<Sheep> sheep;
  std::vector<Missile> missiles;
  std::vector<EmbeddedArrow> shafts;
  std::vector<Effect> effects;
  std::deque<Event> news;
  int tick=0,winner=-1;
  bool finished()const{return winner!=-1;}
  Navigation nav;
 private:
  friend class Community;
  Neighbours space;
  bool changed=true,hasWalls=false;
  bool householdVictory=false; // Only founded settlements depend on surviving households.
  struct Hit{int from,to,amount;bool sever;bool projectile=false;Point release{};};
  std::vector<Hit> hits;
  void generate();
  void frontier(int player);
  void vision();
  void updateStock();
  void ai(int player);
  void produce(Object& b);
  void complete(Object& b);
  void finishUnit(Object& site,Kind k);
  void evict(Object& b);
  void kill(Object& target,int from,bool sever=false);
  void lose(int player);
  void victory();
  void gather(Object& u);
  void trade(Object& u);
  void construct(Object& u,int bonus=0);
  bool attack(Object& u);
  int wallCover(Point a,Point b,const Missile* arrow=nullptr,float begin=0,float end=1,
                float* firstHit=nullptr)const;
  void impacts(Community*);
  void hurt(Community* host=nullptr);
  bool arrowImpact(Missile&,float begin,float end,Community*);
  void advance(Community* host);
  void unit(Object& u,Community* host);
  void issue(Object& u,Order order,bool append=false);
  void next(Object& u);
  Order target(const Object& u,const Object& t)const;
  int acquire(const Object& u,float radius)const;
  int deposit(int player,Kind kind,Point p)const;
  Point nearby(Point origin,float radius,int salt)const;
  Point streetLanding(const Object& house)const;
  bool walkToDoor(Object&,const Object&);
  bool approach(Object& u,const Object& target,float reach);
  bool walk(Object& u,Point goal,float tolerance=.3f);
  void motion();
  void effect(Effect::Type type,const Object& o,int value=0,Point dir={});
};
} // namespace battle::rts
