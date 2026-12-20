#include "council.hpp"
#include "people/model.hpp"
#include "ui/i18n.hpp"
#include <bit>

namespace battle::rts {
using namespace ink;
using std::format;
Council::Council(Session& match,Screen& s,bool visible,std::string_view start,const std::filesystem::path& portraits):
  viewControl(match,s),hud(visible),session(match),screen(s),g(portraits),nickname(match.settings.slots[0].name){
  g.begin(s);
  if(match.mode==Mode::Local)localRivals=(match.settings.muster||match.settings.map==Map::Estuary)?players-1:std::clamp(match.settings.count()-1,1,players-1);
  localSetup=match.settings.muster||match.settings.map!=Map::Plains||match.settings.slots[1].raiders();
  limitChosen=match.settings.limit!=(match.settings.map==Map::Frontier?200:120);
  if(start=="town")page=Page::Town;
  else if(start=="people"||start=="residents")page=Page::Residents;
  else if(start=="contracts")page=Page::Contracts;
  else if(start=="market")page=Page::Market;
  else if(start=="projects")page=Page::Projects;
  else if(start=="accounts")page=Page::Accounts;
  else if(start=="inventory"||start=="personal"||start=="home"){
    page=Page::Inventory;
    bag.store=start=="personal"?Store::Personal:start=="home"?Store::Home:Store::Town;
  }
  else if(start=="clothing")page=Page::Clothing;
  else if(start=="skills")page=Page::Skills;
  else if(start=="fields")page=Page::Fields;
  else if(start=="trader")page=Page::Trader;
  else if(start=="errand")smokeBefore=-11;
  else if(start=="orders")page=Page::Orders;
  else if(start=="armoury")page=Page::Armoury;
  else if(start=="relations")page=Page::Relations;
  else if(start=="justice")page=Page::Justice;
  else if(start=="docks")page=Page::Docks;
  else if(start=="leader")page=Page::Leader;
  else if(start=="war")page=Page::War;
  else if(start=="watch"||start=="roster"){page=Page::Watch;roster=start=="roster";}
  else if(start=="record"){page=Page::Households;showCivic=true;familyId=-1;}
  else if(start=="households"||start=="family"){page=Page::Households;familyId=start=="family"?-1:0;}
  else if(start=="help")page=Page::Help;
  else if(start=="menu")page=Page::Menu;
  else if(start=="none")page=Page::None;
}
bool Council::playing()const{return session.world&&session.ledger()&&(session.authority()||session.verified);}
void Council::enter(bool match){
  confirmSave=false;saveMode.reset();
  offer={};
  viewControl.reset();
  leavingTown=journalOpen=false;
  if(match&&heroMode())page=Page::None;
  showTip=quick=hideGoal=false;drawer=-1;hovered=cardSide=0;
  for(auto& group:controlGroups)group.clear();
  activeGroup=-1;
  selected.clear();inspected=site=index=ledgerPage=0;plan=Kind::Count;
  focus=Field::None;
  manoeuvre=Verb::Go;
  familyPage=rosterPage=0;
  if(!match){familyId=0;showCivic=false;}
  hits.clear();surfaces.clear();map={};follow=drag=pan=mapDrag=false;
  chart={};
  if(match)chart.frame(side().capital);
  keys.fill(false);
  bag.menu={};bag.building=bag.offset=plot=fittingResident=0;
  if(match&&page==Page::Residents&&!town().adults.empty())pick(town().adults[0].id);
  if(!match&&session.mode==Mode::Host)addresses=session.joinAddresses();
}
const Resident* Council::person()const{
  auto& t=town();
  if(!selected.empty())if(auto p=t.find(selected.front()))return p;
  return t.adults.empty()?nullptr:&t.adults[index%t.adults.size()];
}
std::string Council::residentName(int id)const{
  static constexpr const char* women[]={"Adela","Bruna","Clara","Dora","Elsa","Flora","Greta","Hilda",
    "Iris","Joan","Klara","Livia","Mira","Nora","Olive","Petra","Rosa","Sara","Tessa","Vera"};
  static constexpr const char* men[]={"Aldo","Bram","Cato","Dario","Edwin","Felix","Giles","Hugo",
    "Ivo","Jonas","Karl","Lucan","Marcus","Nico","Odo","Peter","Rufus","Simon","Tomas","Victor"};
  unsigned seed=world().personSeed(id);
  bool female=people::Person::generate(seed).body==people::Body::Female;
  return (female?women:men)[hash(seed+3)%std::size(men)];
}
std::string Council::objectName(Kind k)const{
  switch(k){
    case Kind::Town:return std::string(i18n::tr("Town centre"));
    case Kind::Ore:return std::string(i18n::tr("Ore seam"));
    case Kind::Depot:return std::string(i18n::tr("Mine"));
    case Kind::Forge:return std::string(i18n::tr("Smithy"));
    case Kind::Count:return std::string(i18n::tr("None"));
    default:return std::string(i18n::tr(name(k,world().config.slots[session.local].faction)));
  }
}
std::string Council::fit(std::string text,float width,Font font)const{
  text=std::string(i18n::tr(text));
  if(g.lengthRaw(text,font)<=width)return text;
  width-=g.lengthRaw("...",font);
  while(!text.empty()&&g.lengthRaw(text,font)>width)i18n::popUtf8(text);
  return text+"...";
}
void Council::panel(Box b,bool raised){g.panel(b,raised);surfaces.push_back(b);}
void Council::hit(Box b,Action cb,std::string_view hint,Action context){
  hits.push_back({b,std::move(cb),std::string(hint),std::move(context)});
}
void Council::button(Box b,std::string_view txt,Action cb,bool active,std::string_view hint,bool enabled,Action context){
  active=active&&enabled;
  bool over=b.has(mouse)&&enabled;
  g.rect(b,active?gold:over?0x405a60:0x1c2b30,.99f);
  g.fade(b,active?0xbf823f:0x445955,enabled?.29f:.1f,true);
  g.border(b,active||over?gold:0x675e4e,enabled?.85f:.42f);
  if(over&&!active)g.rect({b.x+6,b.y+b.h-2,b.w-12,1},gold,.66f);
  const auto display=i18n::tr(txt);
  auto f=g.length(display,Font::Bold)>b.w-9?Font::Tiny:Font::Bold;
  g.text(b.centre().x,b.centre().z,display,!enabled?dim:active?dark:cream,f,Aln::Middle);
  hit(b,enabled?std::move(cb):Action{},hint,enabled?std::move(context):Action{});
  hits.back().label=txt;
}
void Council::heading(std::string_view title,Mark mark,float height){
  panel({20,96,394,height});
  g.mark(mark,{51,131},30,gold);
  g.text(79,132,i18n::tr(title),cream,Font::Heading);
  button({364,116,30,30},"x",[this]{setPage(Page::None);},false,"Close this panel");
  divider(164);
}
void Council::divider(float y){g.rect({42,y,350,1},line,.57f);}
void Council::label(float y,std::string_view what,std::string_view value,Colour c){
  g.text(42,y,i18n::tr(what),muted);
  g.text(391,y,i18n::tr(value),c,Font::Bold,Aln::Right);
}
void Council::stepper(Box b,std::string_view value,Action minus,Action plus){
  button({b.x,b.y,30,b.h},"-",std::move(minus));
  button({b.x+b.w-30,b.y,30,b.h},"+",std::move(plus));
  g.text(b.centre().x,b.centre().z,i18n::tr(value),cream,Font::Bold,Aln::Middle);
}
void Council::tip(){
  if(!showTip||hoverTime<.28f)return;
  if(bag.menu.active()&&!bag.popover.has(mouse))return;
  for(auto it=hits.rbegin();it!=hits.rend();++it){
    if(!it->box.has(mouse))continue;
    if(it->hint.empty())return;
    const auto msg=i18n::tr(it->hint);
    const auto font=g.length(msg,Font::Body)+46>g.width?Font::Tiny:Font::Body;
    float width=std::min(g.length(msg,font)+30.f,g.width-16.f);
    float x=std::clamp(mouse.x-width*.48f,8.f,g.width-width-8),y=mouse.z>85?mouse.z-50:mouse.z+27;
    g.panel({x,y,width,35});
    g.text(x+15,y+17,fit(std::string(msg),g.width-46,font),cream,font);
    return;
  }
}
void Council::status(){
  std::string text;
  bool council=false;
  if(session.notice>0)text=std::string(i18n::tr(session.status));
  if(playing()&&text.empty()){
    if(world().finished())text=std::string(i18n::tr(world().winner==players?"Draw":
        world().winner==world().config.slots[session.local].team?"Victory":"Defeat"));
    else if(manoeuvre!=Verb::Go)text=std::string(i18n::tr(manoeuvre==Verb::Target?"Click an enemy or advance into the fog    /    Esc to cancel":
        manoeuvre==Verb::Rally?"Choose where to move    /    Esc to cancel":manoeuvre==Verb::Fishery?
        "Choose open water to fish    /    Esc to cancel":manoeuvre==Verb::Patrol?"Choose a patrol point     /     Esc to cancel":"Choose where to advance     /     Esc to cancel"));
    else if(barrier(plan))text=i18n::trf("Drag a {}    Shift to continue    Right click to cancel",objectName(plan));
    else if(plan!=Kind::Count)text=i18n::trf("{}   /   Left click to place   /   Right click to cancel",objectName(plan));
    else if(side().defeated>=0)text=std::string(i18n::tr("Your town has fallen"));
    else if(session.paused)text=std::string(i18n::tr(session.mode==Mode::Local?"Paused":"Paused by host"));
    else if(page!=Page::War&&!(text=warNotice()).empty()){text=std::string(i18n::tr(text));council=true;}
    else if(town().watch.alert(world().tick))text=std::string(i18n::tr(town().watch.hostiles?"Enemies sighted   /   G to inspect the watch":"Watch on alert   /   G to inspect"));
  }
  if(text.empty())return;
  const float left=playing()&&page!=Page::None?426.f:12.f;
  const float right=playing()?g.width-259.f:g.width-12.f;
  const auto font=g.length(text,Font::Bold)+46>right-left?Font::Tiny:Font::Bold;
  const float width=std::min(g.length(text,font)+46.f,right-left);
  const float mid=std::clamp(g.width*.5f,left+width*.5f,right-width*.5f);
  float y=playing()?g.height-120:g.height-54;
  Box message{mid-width*.5f,y-19,width,38};
  if(council){
    panel(message,message.has(mouse));
    hit(message,[this]{setPage(Page::War);},"Open the war council   Shift + G");
  }else g.panel(message);
  g.text(mid,y,fit(text,right-left-46,font),council&&town().war.threatened()?red:gold,font,Aln::Middle);
}
void Council::clockHud(){
  const auto& b=session.ballot;
  if(!b.pending()){
    if(viewControl.active()&&session.speed!=1.f&&!session.paused)
      g.text(g.width-31,35,i18n::trf("{:g}x     0   Request 1x",session.speed),gold,Font::Tiny,Aln::Right);
    return;
  }
  const float x=g.width*.5f-204, y=viewControl.active()?77.f:92.f;
  const auto& name=session.settings.slots[b.proposer].name;
  g.panel({x,y,408,64});
  g.text(x+15,y+19,i18n::trf("{} requests 1x",fit(name,160)),cream,Font::Bold);
  g.text(x+392,y+19,i18n::trf("{}s",session.secondsLeft()),gold,Font::Tiny,Aln::Right);
  g.text(x+15,y+44,i18n::trf("{} of {} agreed",std::popcount(unsigned(b.yes)),
      std::popcount(unsigned(b.voters))),muted,Font::Tiny);
  g.text(x+392,y+44,i18n::tr(b.needs(session.local)?"Y   Agree       N   Decline":"Waiting for everyone"),gold,Font::Tiny,Aln::Right);
}
iso_overlay Council::draw(const Screen* transit){
  if(!hud||page!=Page::War||viewControl.active()||!playing())offer={};
  g.begin(screen);
  surfaces.clear();hits.clear();map={};
  if(playing()){
    if(transit&&(viewControl.active()||page==Page::None)){
      if(!transit->subject&&(world().config.fog||town().hero.outlaw))
        g.fog(*transit,world().sight[session.viewer()].tiles.data(),Vision::side);
      if(hud&&session.ballot.pending())clockHud();
      return g.finish();
    }
    if(viewControl.active()){
      if(hud){eyeHud();if(heroMode())heroHud();clockHud();}
      return g.finish();
    }
    if(world().config.fog||town().hero.outlaw)g.fog(screen,world().sight[session.viewer()].tiles.data(),Vision::side);
    if(heroMode()){
      if(hud){heroMap();clockHud();tip();}
      return g.finish();
    }
    if(hud){
      hovered=!drag&&plan==Kind::Count&&showTip?under(mouse):0;
      markers();top();mapView();
      if(page==Page::None&&plan==Kind::Count){
        if(quick)selectionCard();
        else openingGoal();
      }
      switch(page){
        case Page::Orders:orders();break;
        case Page::Armoury:armoury();break;
        case Page::Relations:relations();break;
        case Page::Justice:justice();break;
        case Page::Docks:docks();break;
        case Page::Town:case Page::Leader:overview();break;
        case Page::Residents:residents();break;
        case Page::Contracts:work();break;
        case Page::Market:market();break;
        case Page::Trader:trader();break;
        case Page::Projects:projects();break;
        case Page::Accounts:accounts();break;
        case Page::Inventory:inventory();break;
        case Page::Clothing:clothing();break;
        case Page::Skills:skills();break;
        case Page::Fields:fields();break;
        case Page::Households:households();break;
        case Page::Watch:case Page::War:watch();break;
        case Page::Help:help();break;
        case Page::Menu:menu();break;
        default:break;
      }
      if(formationVisible())formations();
      groupButtons();
      if(drawer<0)status();
      bar();
      clockHud();
    }
  }else{
    lobby();status();
  }
  tip();
  return g.finish();
}
} // namespace battle::rts
