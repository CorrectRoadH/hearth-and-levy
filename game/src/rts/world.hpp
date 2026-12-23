#pragma once
#include "navigation.hpp"
#include "skiff.hpp"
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
  bool wallCrew=false; // A scheduled shift may cover adjoining bays. Direct orders never do.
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
  uint8_t traffic=0; // Host counts use of the approach. Guests see its wear grade.
  std::vector<Product> queue;
  std::vector<int> sheltered;
  static constexpr int streetLimit=12;
  std::vector<Point> street; // entrance to the existing public or district road
  uint32_t appearance=0; // Independent of the job, clothing and combat role.
  people::Outfit outfit; // Public appearance, without prices, wear or household information.
  Resource cargo=Resource::Food;
  int load=0;
  int tradePartner=-1; // Host-only safe conduct while on a contracted trade route.
  Arms arms{};
  uint8_t stones=0; // Finite throws in hand, separate from carried building materials.
  bool loosedStone=false; // Keep the follow-through after releasing the last stone.
  bool recon=false; // Host only. A deep scout has been spotted on a rival approach.
  bool levy=false; // A civilian called up to fight with the equipment on hand.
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
  bool bow()const{return arms.weapon==Resource::Bow;}
  bool spear()const{return arms.weapon==Resource::WarSpear;}
  bool stick()const{return arms.weapon==Resource::Stick;}
  bool stone()const{return arms.weapon==Resource::Pebble&&stones>0;}
  bool throwing()const{return stone()||(loosedStone&&swing>=0);}
  bool bare()const{return kind==Kind::Worker&&arms.weapon==Resource::Count;}
  bool countering()const{return kind==Kind::Worker&&order.task==Task::Guard&&order.response;}
  bool shield()const{return arms.shield&&arms.weapon==Resource::Sword;}
  bool shieldCovers(Point origin)const{
    return shield()&&dot((origin-p).unit(),drive::forward(angle))>.36f;
  }
  // An equipped civilian keeps the same body, work history and training.
  // The weapon determines reach and technique. Drilling improves cadence.
  Kind attackKind()const{
    if(!mobile(kind)||kind==Kind::Trader||kind==Kind::Ram)return kind;
    if(bow())return Kind::Bowman;
    if(spear())return Kind::Spear;
    if(arms.weapon==Resource::Sword)return kind==Kind::Champion?kind:Kind::Guard;
    return Kind::Worker;
  }
  int cooldown()const{
    if(throwing())return 22;
    if(stick())return 19;
    if(bare())return 16;
    const Kind technique=attackKind();
    return spec(technique).cooldown+(kind==Kind::Worker&&technique!=kind?3:0);
  }
  void pose(Stance next,int tick){
    if(stance==next)return;
    preparation=stance==Stance::WindUp&&(striking(next)||next==Stance::LetDown)
        ? uint8_t(std::clamp(tick-stanceSince,0,bow()?drive::drawTicks:drive::heavyTicks)) : 0;
    stance=next;
    stanceSince=tick;
  }
  bool checked=false;
  int lost=0, kills=0;
  Point impact{};
  Stride lastStride{}, stride{};
  float wheel=0,entrySpeed=0;
  int watchUntil=0, watchStep=0;
  bool urgent=false;
  bool alive()const{return hp>0;}
  bool complete()const{return built>=spec(kind).seconds*tickRate*100;}
  float progress()const{return complete()?1.f:float(built)/(spec(kind).seconds*tickRate*100.f);}
  float radius()const{return spec(kind).radius;}
  bool afloat=false;
  bool active() const{return alive()&&!inside&&!afloat;}
  bool armedThreat()const{
    if(military(kind)||levy)return true;
    // Carrying a hunting bow is peaceful. A visible draw, a strike or
    // a deliberate advance counts even before the first wound.
    return kind==Kind::Worker&&(bandit(owner)||countering()||order.task==Task::Attack||order.task==Task::AttackMove||
           stance==Stance::WindUp||stance==Stance::Guard||striking(stance)||swing>=0);
  }
  static constexpr int gateTicks=tickRate;
  static constexpr float hinge=1.73f;
  uint8_t gate=0,previousGate=0; // Swing of the leaves, from fully open to barred.
  bool gateOpen()const{return kind==Kind::Gate&&gate==0;}
  float gateAngle(float alpha=1.f)const{
    return (1.f-ease(std::lerp(float(previousGate),float(gate),alpha)/gateTicks))*pi*.5f;
  }
  bool hasCover()const{return fortification(kind)&&progress()>.41f;}
  bool raisedWall()const{return hasCover()&&!gateOpen();}
  bool blocksReach(Point from,Point to)const;
  float halfSpan()const{return kind==Kind::Gate?1.84f:.946f;}
  float halfDepth()const{return kind==Kind::Wall?.603f:.19f;}
  float coverHeight()const{
    if(kind==Kind::Gate)return 2.36f;
    if(kind==Kind::Palisade)return 2.14f;
    return progress()>.84f?2.54f:1.90f;
  }
  // Fields and bare foundations have no standing wall at shoulder height.
  bool lowTarget()const{
    return kind==Kind::Farm||kind==Kind::Pasture||(building(kind)&&!complete()&&progress()<=.41f);
  }
  bool idleWorker() const{return active()&&kind==Kind::Worker&&order.task==Task::Idle&&!enemy;}
};
struct Sheep {
  int id=0,owner=0,pen=0,born=0,fleece=0,next=0,shearer=0;
  Point p{},prev{},goal{};
  float facing=0,gait=0,previousFacing=0,previousGait=0;
  float moving=0,previousMoving=0;
  // Only the host chooses a pen, a route through its gate, and grazing stops.
  enum class Yard : uint8_t { Loose, Approach, Enter, Graze };
  Yard yard=Yard::Loose;
  float pace=0;
  Route path;
  float size(float ageDays)const{
    return (.942f+.108f*random(id+412u))*(.584f+.416f*ease(ageDays));
  }
  static constexpr float stride=.796f;
  void blend(){
    previousMoving=moving;
    bool walking=(p-prev).sq()>sq(.001f)||std::abs(wrap(facing-previousFacing))>.021f;
    moving=std::clamp(moving+(walking?.16f:-.108f),0.f,1.f);
  }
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
  bool rallied=false; // New soldiers and a raised militia gather at the flag.
  Point rally{};
  static constexpr int cart=18,guildCart=27;
  int cartLoad()const{return has(Tech::Caravan)?guildCart:cart;}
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
  float draw=0, startHeight=0, endHeight=0; // A positive draw is a freely aimed shot.
  bool stone=false;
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
  static constexpr int side=int(edge); // two metres per cell
  static constexpr size_t area=side*side;
  static_assert(area%4==0); // four visibility values in one packed byte
  // Each side owns a contiguous, independently copyable heap grid. Most
  // towns reveal only a few rows, particularly in the opening minutes.
  class Tiles {
   public:
    Tiles():cells(area){}
    size_t size()const{return area;}
    const uint8_t* data()const{return cells.data();}
    auto begin()const{return cells.begin();}
    auto end()const{return cells.end();}
    auto begin(){touch(0,area);return cells.begin();}
    auto end(){return cells.end();}
    const uint8_t& operator[](size_t i)const{return cells[i];}
    uint8_t& operator[](size_t i){touch(i,i+1);return cells[i];}
    void fill(uint8_t value){
      std::ranges::fill(cells,value);
      first=value?0:area;
      last=value?area:0;
    }
    bool operator==(const Tiles& other)const{return cells==other.cells;}
   private:
    friend struct Vision;
    std::vector<uint8_t> cells;
    size_t first=area,last=0;
    void touch(size_t from,size_t to){first=std::min(first,from);last=std::max(last,to);}
  } tiles;
  void remember();
  void share(Vision&);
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
// Part of the original terrain, like the river bed. The renderer can show
// a distant crown without obtaining the live state of a hidden resource.
struct CanopyTree {
  int id;
  Point p;
  bool young;
  bool operator==(const CanopyTree&)const=default;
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
  bool limitedSight(int viewer) const {
    return viewer>=0&&viewer<owners&&(config.fog||bandit(viewer));
  }
  bool nearTown(int player,Point p)const;
  uint32_t personSeed(int id) const{
    return id>0&&id<int(objects.size())&&objects[id].id==id?objects[id].appearance:config.seed+uint32_t(id);
  }
  Faction faction(int owner)const{
    return owner>=0&&owner<players?config.slots[owner].faction:Faction::Barbarian;
  }
  bool allied(int a,int b)const{
    if(bandit(a)||bandit(b))return a==b;
    return a>=0 && b>=0 && a<players && b<players && config.slots[a].team==config.slots[b].team;
  }
  bool valid(int id)const{return id>0 && id<int(objects.size()) && objects[id].id==id && objects[id].alive();}
  // A trade pact permits passage and suspends hostility between its two
  // signatories. It never grants a teammate's vision or command rights.
  std::array<uint8_t,players> tradePacts{};
  bool truce(int a,int b)const{
    return managed&&a>=0&&b>=0&&a<players&&b<players&&(tradePacts[a]&(1u<<b));
  }
  bool enemy(int a,int b)const{return a>=0 && b>=0 && a<owners && b<owners && !allied(a,b) && !truce(a,b);}
  bool safeConduct(int player,const Object& u)const{
    return (managed&&allied(player,u.order.passage))||
           (u.kind==Kind::Trader&&!u.controlled()&&allied(player,u.tradePartner));
  }
  bool canPlace(int player,Kind k,Point p,bool ai=false)const;
  int exchange(int resource,bool buying) const;
  int count(int player,Kind k,bool ready=true)const;
  int damage(const Object& u,const Object& enemy)const;
  int power(const Object& u)const;
  int armour(const Object& u)const;
  float range(const Object& u)const;
  int caravanGold(int player,Point from,Point to)const;
  uint64_t digest()const;
  void notify(int player,std::string text,Point p);
  bool managed=false;
  Settings config;
  std::array<Realm,owners> sides{};
  std::array<Vision,owners> sight{};
  std::array<int,3> rates{62,71,88};
  std::deque<Object> objects{1}; // ID zero means no target, IDs are stable for the match.
  std::vector<int> actors,structures,sources,remains;
  std::vector<CanopyTree> canopy;
  std::vector<Sheep> sheep;
  std::vector<Skiff> boats;
  std::vector<Shoal> shoals;
  const Skiff* skiff(int port)const{
    auto it=std::ranges::find(boats,port,&Skiff::port);
    return it==boats.end()?nullptr:&*it;
  }
  std::vector<Missile> missiles;
  std::vector<EmbeddedArrow> shafts;
  std::vector<Effect> effects;
  std::deque<Event> news;
  uint32_t told=0; // how many there have been, with those no longer kept
  int tick=0,winner=-1;
  bool finished()const{return winner!=-1;}
  Navigation nav;
 private:
  friend class Community;
  bool settlementRoads=false;
  void connectStreets();
  void sampleTraffic();
  Neighbours space;
  bool changed=true,hasWalls=false;
  bool householdVictory=false; // Only founded settlements depend on surviving households.
  std::array<bool,players> ledBands{};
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
  void consumeUnit(Object& node);
  void gather(Object& u);
  void trade(Object& u);
  void construct(Object& u,int bonus=0);
  bool attack(Object& u,Community* host=nullptr);
  Point stoneOrigin(const Object&)const;
  void launch(Object&,Missile,Community*);
  int wallCover(Point a,Point b,const Missile* arrow=nullptr,float begin=0,float end=1,
                float* firstHit=nullptr)const;
  void impacts(Community*);
  void hurt(Community* host=nullptr);
  bool arrowImpact(Missile&,float begin,float end,Community*);
  int projectileDamage(int force,bool tower,Point release,const Object& victim,bool stone=false)const;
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
