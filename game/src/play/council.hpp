#pragma once
#include "rts/app.hpp"
#include "first_person.hpp"
#include "overview.hpp"
#include "rts/session.hpp"
#include "ui/canvas.hpp"
#include <functional>
#include <format>
#include <optional>

namespace battle::rts {
void configureLocalRivals(Settings&,int rivals);

enum class Page { None, Town, Residents, Contracts, Market, Projects, Accounts, Inventory, Clothing, Help, Menu, Skills, Fields, Watch, Households, Trader, War, Leader, Orders, Armoury, Relations, Justice, Docks };

class Council {
  friend class GameLink;
  friend class GameActions;
 public:
  Council(Session&,Screen&,bool visible,std::string_view panel,const std::filesystem::path& portraits);
  FirstPerson viewControl;
  void input(const Input&);
  void move(float seconds);
  void enter(bool match);
  std::optional<Point> fieldOpening(bool focusArmy);
  iso_overlay draw(const Screen* transit=nullptr);
  std::vector<int> selected;
  bool hud=true;
  void smoke(Window*,int frame);
  bool smokeComplete=false;

 private:
  using Action=std::function<void()>;
  struct Hit { Box box;Action action;std::string hint;Action context;std::string label{};};
  enum class Store { Town, Personal, Home };
  struct ItemMenu {
    Resource good=Resource::Count;
    int resident=0,house=0,quantity=1,serial=0;
    float y=0;
    bool active()const{return good!=Resource::Count;}
  };
  struct InventoryPanel {
    Store store=Store::Town;
    int offset=0,rows=0,building=0;
    bool showEmpty=false;
    ItemMenu menu;
    Box popover{};
  } bag;
  struct RaidOffer {
    int attacker=-1;
    WarNotice notice{};
    bool confirming=false;
  } offer;
  int projectGroup=0,workGroup=0,plot=0;
  int fittingResident=0;
  bool roster=false,limitChosen=false,localSetup=false;
  bool confirmSave=false,hasSave=false;
  std::optional<Mode> saveMode;
  int localRivals=1;
  std::array<std::vector<int>,4> controlGroups;
  int activeGroup=-1;
  int rosterPage=0,familyPage=0,familyId=0;
  bool showCivic=false;
  Verb manoeuvre=Verb::Go;
  Resource article=Resource::Sword;
  int borderSeat=-1,caseId=0,confirmExile=0,portId=0;
  bool canDirect(int)const;
  void chooseGroup(int type);
  void field(FieldOrder order,Point p={},int target=0);
  void fieldCursor(Verb action);
  void orders();
  void armoury();
  void relations();
  void justice();
  void docks();
  Point planStart{};
  Request draft;
  enum class Field { None, Address, Name };
  Session& session;
  Screen& screen;
  Canvas g;
  std::vector<Hit> hits;
  std::vector<Box> surfaces;
  Box map{};
  Overview chart;
  Page page=Page::None;
  int drawer=-1,hovered=0,cardSide=0;
  bool quick=false,hideGoal=false;
  float hoverTime=0;
  Point hintOrigin{};
  void focusObject(int id,bool extend=false);
  void selectionCard();
  void openingGoal();
  void startPlan(Kind kind,bool defer);
  float pickHeight(const Object&)const;
  std::filesystem::path smokeSave;
  int smokeHouse=0,smokeActor=0,smokeBefore=0;
  bool smokeEntered=false,smokeCollected=false;
  Point mouse{},down{},origin{};
  bool drag=false,pan=false,mapDrag=false,follow=false,showTip=false;
  int index=0,inspected=0,site=0,ledgerPage=0,partner=0;
  Job job=Job::Timber;
  bool workOrders=false;
  int workCategory=0,helpCategory=0;
  Resource good=Resource::Wood;
  int amount=8,ask=2;
  Kind plan=Kind::Count;
  bool queue=true;
  Field focus=Field::None;
  bool replace=false;
  std::string address="127.0.0.1:27770",nickname;
  std::vector<std::string> addresses;
  std::array<bool,256> keys{};
  bool playing()const;
  const World& world()const{return *session.world;}
  const TownView& town()const{return *session.ledger();}
  const Realm& side()const{return world().sides[session.viewer()];}
  const Resident* person()const;
  std::string residentName(int id)const;
  std::string activity(const Resident&,const Object&)const;
  std::string goodsOwner(const Resident&)const;
  std::string objectName(Kind k)const;
  std::string fit(std::string text, float width, Font font=Font::Bold) const;
  void command(Command c){session.command(std::move(c));}
  void setPage(Page);
  void pick(int id,bool extend=false);
  void centre(Point);
  Point ground(Point)const;
  Point project(Point,float above=0)const;
  int under(Point)const;
  void mapMove(Point);
  void select(Point,bool);
  void rightClick(Point);
  void key(int);
  bool covered(Point)const;
  void panel(Box,bool raised=false);
  void hit(Box,Action,std::string_view hint={},Action context={});
  void button(Box,std::string_view,Action,bool active=false,std::string_view hint={},bool enabled=true,
              Action context={});
  void label(float y,std::string_view what,std::string_view value,Colour colour=ink::cream);
  void divider(float y);
  void heading(std::string_view title,Mark,float height);
  void stepper(Box,std::string_view,Action minus,Action plus);
  void lobby();
  void matchRules(float y);
  void top();
  void bar();
  void mapView();
  bool ownSoldier(int id) const;
  bool onDelivery(const Resident&) const;
  bool canCommand(int id) const;
  void saveGroup(int slot);
  void recallGroup(int slot);
  void refreshGroups();
  Box groupBox() const;
  void groupButtons();
  bool formationVisible() const;
  Box formationBox() const;
  void formations();
  void markers();
  void overview();
  void leadership();
  void errandCard();
  void errandHud(const Resident&,const Object&);
  void errandKey();
  void errandOrder(int serial,int resident,bool cancel=false);
  void locateErrand(int serial);
  std::optional<Point> errandTarget() const;
  std::string errandTitle() const;
  std::string errandHint() const;
  void watch();
  void war(const WatchReport&);
  void warBanner();
  bool raidTerms();
  bool envoysOut() const;
  void householdVotes(int issue);
  void warOrders(int issue,const WatchReport&);
  bool needsWarConsent() const;
  int warIssue() const;
  std::string warNotice() const;
  std::optional<Point> expeditionCentre() const;
  void households();
  void familyDetail(const Family&,const HouseholdStock&);
  void direct(Point);
  void openFamily(int id,bool civic=false);
  void civicRecord(const Family&,const HouseholdStock&);
  void muster(Job filter);
  void residents();
  void residentOrders(const Resident&,const std::vector<int>&);
  void work();
  void changePerson(int delta);
  void residentPicker(const Resident&,float);
  void stores(Store,int building=0);
  void inventory();
  void itemMenu(const Resident&,int count,const Item* garment);
  void outfit(people::Slot);
  void clothing();
  void skills();
  void fields();
  void market();
  void trader();
  void projects();
  void accounts();
  void help();
  void menu();
  void eyeHud();
  bool heroMode()const{return playing()&&session.settings.slots[session.local].hero;}
  bool heroInput(const Input&);
  void heroHud();
  void heroMap();
  bool journalOpen=false,leavingTown=false;
  void clockHud();
  void status();
  void tip();
};
} // namespace battle::rts
