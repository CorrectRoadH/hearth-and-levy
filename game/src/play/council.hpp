#pragma once
#include "rts/app.hpp"
#include "rts/session.hpp"
#include "ui/canvas.hpp"
#include <functional>
#include <format>

namespace battle::rts {
enum class Page { None, Town, Residents, Contracts, Market, Projects, Accounts, Help, Menu };

class Council {
 public:
  Council(Session&,Screen&,bool visible,std::string_view panel);
  void input(const Input&);
  void move(float seconds);
  void enter(bool match);
  iso_overlay draw();
  std::vector<int> selected;
  bool hud=true;
  void smoke(HWND,int frame);

 private:
  using Action=std::function<void()>;
  struct Hit { Box box;Action action;std::string hint;};
  enum class Field { None, Address, Name };
  Session& session;
  Screen& screen;
  Canvas g;
  std::vector<Hit> hits;
  std::vector<Box> surfaces;
  Box map{};
  Page page=Page::Town;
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
  void hit(Box,Action,std::string_view hint={});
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
  void residents();
  void work();
  void market();
  void projects();
  void accounts();
  void help();
  void menu();
  void status();
  void tip();
};
} // namespace battle::rts
