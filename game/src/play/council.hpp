#pragma once
#include "rts/app.hpp"
#include "first_person.hpp"
#include "overview.hpp"
#include "preferences.hpp"
#include "saved_towns.hpp"
#include "rts/session.hpp"
#include "ui/canvas.hpp"
#include "ui/i18n.hpp"
#include <functional>
#include <format>
#include <optional>

namespace battle::rts {
void configureLocalRivals(Settings&,int rivals,Seat level=Seat::Normal);

// Pages that lie over the lobby or a match.
enum class Overlay { None, Preferences, Towns, Result, Guide };
enum class Page { None, Town, Residents, Contracts, Market, Projects, Accounts, Inventory, Clothing, Help, Menu, Skills, Fields, Watch, Households, Trader, War, Leader, Orders, Armoury, Relations, Justice, Docks };

// What the settings page tells about this computer.
struct Machine {
  std::string card,system;
  std::vector<std::string> cards;
  std::filesystem::path folder;  // of settings, saved towns and the log
};

class Council {
  friend class GameLink;
  friend class GameActions;
 public:
  Council(Session&,Screen&,Preferences&,bool visible,std::string_view panel);
  FirstPerson viewControl;
  Machine machine;
  Window* window=nullptr;
  SavedTowns towns;
  bool newLand=false;  // each match gets a seed of its own
  void input(const Input&);
  void move(float seconds);
  void enter(bool match);
  std::optional<Point> fieldOpening(bool focusArmy);
  iso_overlay draw(const Screen* transit=nullptr);
  std::vector<int> selected;
  bool hud=true;
  void smoke(Window&,int frame);
  bool smokeComplete=false;
  // Keeps the running match before its host leaves it.
  void keepTown();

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
  int localRivals=1;
  Seat rivalLevel()const{return Seat(int(Seat::Easy)+prefs.rivals);}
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
  enum class Field { None, Address, Name, Chat };
  Overlay overlay=Overlay::None;
  bool resumeAfter=false;  // a match that only waits for the page over it
  struct Shelf {
    static constexpr int rows=7;
    int first=0;
    std::filesystem::path doomed;  // waits for a second click
  } shelf;
  std::optional<SavedTown> resuming;  // a shared match that waits for its players
  float sinceSave=0;
  bool resultShown=false,rematch=false;
  void openOverlay(Overlay);
  void closeOverlay();
  bool overlayKey(int);
  void drawOverlay();
  Box sheet(float wide,float high,Mark,std::string_view title);
  void townsPage();
  void scrollTowns(int by);
  void openTown(const SavedTown&);
  bool saveTown(bool automatic);
  void resultPage();
  void guidePage();
  int guideTopic=0;
  void tend(float seconds);
  void startMatch();
  Colour sideColour(int owner)const;
  // What was said and what happened, newest last.
  struct Bulletin {
    std::string who,text;
    Colour colour=ink::cream;
    double time=0;
    std::optional<Point> place;
  };
  std::deque<Bulletin> feed;
  uint32_t newsSeen=0;
  double chatSeen=-1;
  std::string words;    // of the line being written
  bool toAllies=false;  // rather than to everyone
  bool leaveAsked=false,yieldAsked=false;
  bool canTalk()const{return session.mode==Mode::Host||session.mode==Mode::Guest;}
  bool hasAllies()const;
  void talk(bool on);
  bool typing(const Input&);
  bool enterTaken=false;  // by a question that this key has answered
  void gather();
  void bulletins();
  void chatLine(Box);
  void lobbyChat();
  enum class Chapter { Display, Graphics, Interface, Controls, Keys, Game, About, Count };
  struct Chooser {
    Chapter chapter=Chapter::Display;
    Topic topic=Topic::View;
    int waiting=-1;  // the action that takes the next key
    int row=-1;      // reached with the arrow keys
    float y=0;
    Box area{};
    std::vector<std::pair<Action,Action>> steps;
    std::string note;
  } chooser;
  std::function<void(Point)> dragging;
  void preferenceKey(int);
  void takeKey(int);
  void preferencePage();
  void displayOptions();
  void graphicsOptions();
  void interfaceOptions();
  void controlOptions();
  void keyOptions();
  void gameOptions();
  void about();
  void usual(Chapter);
  Box option(std::string_view name,std::string_view about,Action less,Action more);
  void choice(Box,std::string_view value,Action less,Action more);
  void toggle(Box,bool on,Action flip);
  void slider(Box,int value,int low,int high,int step,std::string_view text,std::function<void(int)> set);
  Session& session;
  Screen& screen;
  Preferences& prefs;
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
  std::filesystem::path smokeFolder;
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
  std::string address,nickname;
  std::vector<std::string> addresses;
  std::array<bool,256> keys{};
  std::array<int,Key::Count> meant{};  // the meaning of a key when it went down
  bool waitingForFocus=false;
  bool playing()const;
  const World& world()const{return *session.world;}
  const TownView& town()const{return *session.ledger();}
  const Realm& side()const{return world().sides[session.viewer()];}
  const Resident* person()const;
  std::string residentName(int id)const;
  std::string activity(const Resident&,const Object&)const;
  std::string goodsOwner(const Resident&)const;
  std::string objectName(Kind k)const;
  // Cuts a text that is too long, in the language of the player.
  std::string fit(std::string_view text, float width, Font font=Font::Bold) const;
  std::string cut(std::string text, float width, Font font=Font::Bold) const;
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
  void key(int meaning,int pressed);
  int meaning(const Input&);
  // With the keys of this player. Checks and MCP clients read the English one.
  std::string english(std::string_view text)const{return prefs.spell(text,viewControl.active()?InPerson:InTown);}
  std::string spelt(std::string_view text)const{return english(i18n::tr(text));}
  std::string spoken;  // the choice of language that is in force
  void speak();
  bool covered(Point)const;
  void panel(Box,bool raised=false);
  void hit(Box,Action,std::string_view hint={},Action context={});
  // Draws a button with a finished text, such as the name of a key.
  void plate(Box,const std::string& shown,std::string label,Action,bool active,std::string_view hint,bool enabled,Action context);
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
  void researchPage();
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
