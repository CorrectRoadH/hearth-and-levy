#pragma once
#include "rts/app.hpp"
#include "first_person.hpp"
#include "rts/session.hpp"
#include "ui/canvas.hpp"
#include <functional>
#include <format>

namespace battle::rts {
enum class Page { None, Town, Residents, Contracts, Market, Projects, Accounts, Inventory, Clothing, Help, Menu, Skills, Fields, Watch, Households, Trader };

class Council {
 public:
  Council(Session&,Screen&,bool visible,std::string_view panel,const std::filesystem::path& portraits);
  FirstPerson viewControl;
  void input(const Input&);
  void move(float seconds);
  void enter(bool match);
  iso_overlay draw();
  std::vector<int> selected;
  bool hud=true;
  void smoke(HWND,int frame);
  bool smokeComplete=false;

 private:
  using Action=std::function<void()>;
  struct Hit { Box box;Action action;std::string hint;Action context;};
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
  int projectGroup=0,workGroup=0,plot=0;
  int fittingResident=0;
  bool roster=false;
  int rosterPage=0,familyPage=0,familyId=0;
  Verb manoeuvre=Verb::Go;
  Point planStart{};
  Request draft;
  enum class Field { None, Address, Name };
  Session& session;
  Screen& screen;
  Canvas g;
  std::vector<Hit> hits;
  std::vector<Box> surfaces;
  Box map{};
  Page page=Page::Town;
  int smokeHouse=0,smokeActor=0,smokeBefore=0;
  bool smokeEntered=false,smokeCollected=false;
  Point mouse{},down{},origin{};
  bool drag=false,pan=false,mapDrag=false,follow=false;
  int index=0,inspected=0,site=0,ledgerPage=0,partner=0;
  Job job=Job::Timber;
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
  const Realm& side()const{return world().sides[session.local];}
  const Resident* person()const;
  std::string residentName(int id)const;
  std::string goodsOwner(const Resident&)const;
  std::string objectName(Kind k)const;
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
  void button(Box,std::string_view,Action,bool active=false,std::string_view hint={},bool enabled=true);
  void label(float y,std::string_view what,std::string_view value,Colour colour=ink::cream);
  void divider(float y);
  void heading(std::string_view title,Mark,float height);
  void stepper(Box,std::string_view,Action minus,Action plus);
  void lobby();
  void top();
  void bar();
  void mapView();
  void markers();
  void overview();
  void watch();
  void households();
  void familyDetail(const Family&,const HouseholdStock&);
  void direct(Point);
  void openFamily(int id);
  void muster(Job filter);
  void residents();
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
  void status();
  void tip();
};
} // namespace battle::rts
