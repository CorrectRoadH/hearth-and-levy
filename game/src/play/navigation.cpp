#include "council.hpp"
#include "item_art.hpp"
#include "ui/i18n.hpp"
#include <span>

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
struct RouteTab {Page page;Mark symbol;std::string_view label,hint;};
constexpr RouteTab townTabs[]{
  {Page::Town,Mark::Castle,"Town","Current needs, progress and errands   1"},
  {Page::Leader,Mark::Laurel,"Leader","Appoint a leader and set a goal"},
  {Page::Justice,Mark::Flag,"Town court","Review debts and complaints"},
  {Page::Contracts,Mark::Coin,"Work & pay","Set the charter and job incentives   3"},
  {Page::Accounts,Mark::Flag,"Accounts","Treasury, wages and recent activity   6"}};
constexpr RouteTab peopleTabs[]{
  {Page::Residents,Mark::Person,"People","Meet residents and take direct control   2"},
  {Page::Households,Mark::House,"Households","Homes, meals and family budgets   U"},
  {Page::Skills,Mark::Laurel,"Life skills","Experience and inheritance   L"},
  {Page::Clothing,Mark::Helmet,"Clothing","Request a fitted garment   8"}};
constexpr RouteTab buildTabs[]{
  {Page::Projects,Mark::House,"Build","Choose a site and pay for construction   5"},
  {Page::Docks,Mark::Flag,"Fishing","Build a wharf and manage fishing crews"},
  {Page::Fields,Mark::Flag,"Farms","Choose what to sow and inspect crops"}};
constexpr RouteTab tradeTabs[]{
  {Page::Market,Mark::Coin,"Trade","Prices, demand and trading partners   4"},
  {Page::Inventory,Mark::Castle,"Inventory","Town stores, belongings and chests   I"},
  {Page::Relations,Mark::Flag,"Neighbours","Free trade, visitors and settlement rights"},
  {Page::Trader,Mark::Person,"Trader","Appoint a trader and set priorities   T"}};
constexpr RouteTab watchTabs[]{
  {Page::Orders,Mark::Swords,"Orders","Take command of residents or raise a militia   B"},
  {Page::Armoury,Mark::Helmet,"Armoury","Loans, purchases and manufacturing"},
  {Page::Watch,Mark::Shield,"Watch","Train and position guards   G"},
  {Page::War,Mark::Swords,"War council","Respond to threats and supply petitions   Shift + G"}};
constexpr std::span<const RouteTab> groups[]{townTabs,peopleTabs,buildTabs,tradeTabs,watchTabs};
}

void Council::top(){
  const auto& t=town();
  const auto& w=world();
  const auto faction=w.config.slots[session.local].faction;
  const Box crest{20,16,191,59};
  panel(crest);
  g.mark(faction==Faction::Medieval?Mark::Castle:faction==Faction::Rome?Mark::Eagle:Mark::Helmet,{53,46},35);
  g.label(84,33,session.online()?(session.authority()?"HOST":"GUEST"):"SETTLEMENT");
  g.text(83,55,i18n::tr(name(faction)),cream,Font::Button);
  hit(crest,[this]{follow=false;centre(side().capital);},"Return to the town centre   Home");

  // Keep a founding camp focused on things it can use. The first smith,
  // weapon, or an inspection of the watch expands the military stores.
  const bool arms=side().ore||t.armoury[Resource::Sword]||t.watch.guards||t.watch.archers||
    page==Page::Watch||page==Page::War||w.count(session.local,Kind::Forge,false);
  int total=int(t.adults.size());
  for(const auto& f:t.families)total+=int(f.children.size());
  const int columns=arms?7:5;
  const float stepX=std::min(129.f,(g.width-586)/columns);
  const float left=(g.width-86-stepX*columns)*.5f;
  panel({left,16,stepX*columns,55});
  for(int i=0;i<columns;++i){
    const bool pop=i==columns-1;
    const Resource item=pop?Resource::Gold:Resource(i);
    const int count=pop?total:t.balance(side(),item);
    const float x=left+i*stepX;
    const Box b{x,16,stepX,55};
    if(b.has(mouse))g.rect(b.inset(2),light,.48f);
    if(i)g.rect({x,26,1,34},line,.63f);
    if(pop)g.mark(Mark::Person,{x+23,43},26,brass);
    else g.portrait(int(item),{x+26,43},37);
    const auto counterText=pop?format("{} / {}",total,w.config.limit):std::to_string(count);
    const auto f=g.length(counterText,Font::Button)>stepX-47?Font::Bold:Font::Button;
    const bool urgent=!pop&&(item==Resource::Food?count<total:
      item==Resource::Wood?count<10:!count&&t.market.wanted[item]>0);
    g.text(x+(pop?41:49),43,counterText,urgent?red:cream,f);
    std::string note;
    if(pop)note=i18n::trf("{} adults and {} children   Open households",t.adults.size(),total-int(t.adults.size()));
    else{
      note=format("{} {}   {}",count,i18n::tr(name(item)),i18n::tr(portraits::purpose(item)));
      if(t.market.wanted[item])note+=i18n::trf("   Need {} more",t.market.wanted[item]);
    }
    hit(b,[this,pop,item]{
      if(pop)openFamily(0);
      else if(item==Resource::Sword)setPage(Page::Armoury);
      else if(item==Resource::Gold)setPage(Page::Accounts);
      else{good=item;setPage(Page::Market);}
    },note);
  }
  const int minutes=(360+(w.tick%Community::day)*1440/Community::day)%1440;
  float x=g.width-292;
  panel({x,16,272,59});
  g.label(x+16,33,i18n::trf("DAY {}",1+w.tick/Community::day));
  g.text(x+15,55,format("{:02}:{:02}",minutes/60,minutes%60),cream,Font::Button);
  const bool host=session.authority();
  const Box pause{x+86,25,47,41},menu{x+215,25,47,41};
  button(pause,"",[this]{session.pause(!session.paused);},session.paused,
     host?(session.paused?"Resume   Space":"Pause   Space"):"The host controls time",host);
  g.mark(session.paused?Mark::Play:Mark::Pause,pause.centre(),20,host?(session.paused?dark:cream):dim);
  button({x+137,25,63,41},format("{:g}x",session.speed),[this,host]{
    if(host)session.cycleRate();else session.requestNormal();
  },false,host?"Change pace   Left or right click   0 for normal":"Request normal speed   0",
    host||session.speed!=1.f,[this,host]{if(host)session.cycleRate(-1);});
  button(menu,"",[this]{setPage(page==Page::Menu?Page::None:Page::Menu);},page==Page::Menu,
    "Match settings and controls   Esc");
  g.mark(Mark::Cog,menu.centre(),24,page==Page::Menu?dark:brass);
}

void Council::bar(){
  const float stride=148,y=g.height-74;
  float x=(g.width-float(std::size(groups))*stride)*.5f;
  panel({x-8,y-8,stride*std::size(groups)+16,65});
  for(int i=0;i<int(std::size(groups));i++,x+=stride){
    auto items=groups[i];
    const auto top=items[0];
    bool active=std::ranges::find(items,page,&RouteTab::page)!=items.end();
    Box primary{x+1,y,114,49},more{x+115,y,31,49};
    const bool over=primary.has(mouse)||more.has(mouse)||i==drawer;
    const Colour tint=active?dark:over?gold:cream;
    if(active||over){
      g.rect({x+1,y,145,49},active?gold:blue,.97f);
      g.fade({x+1,y,145,49},active?0xb18142:light,.32f,true);
    }
    g.mark(top.symbol,{x+23,y+24},26,active?dark:brass);
    g.text(x+43,y+24,i18n::tr(top.label),tint,Font::Button);
    g.mark(Mark::Down,more.centre(),12,active?dark:brass);
    if(i)g.rect({x-1,y+7,1,35},brass,.24f);
    auto expand=[this,i]{drawer=drawer==i?-1:i;showTip=false;};
    hit(primary,[this,top]{
      if(top.page==Page::Watch)roster=false;
      setPage(page==top.page?Page::None:top.page);
    },top.hint,expand);
    hit(more,expand,i18n::trf("More options for {}",i18n::tr(top.label)));
    if(drawer!=i)continue;
    const float h=float(items.size())*45.f+16;
    const Box list{x-33,y-h-15,212,h};
    panel(list);
    for(int j=0;j<int(items.size());++j){
      auto tab=items[j];Box b{list.x+8,list.y+8+45*j,196,43};
      bool current=tab.page==page;
      if(b.has(mouse)||current)g.rect(b,current?light:blue);
      g.mark(tab.symbol,{b.x+21,b.centre().z},21,brass);
      g.text(b.x+45,b.centre().z,i18n::tr(tab.label),current?gold:cream,Font::Bold);
      hit(b,[this,tab]{
        if(tab.page==Page::Inventory)stores(Store::Town);
        else if(tab.page==Page::Households)openFamily(0);
        else{if(tab.page==Page::Watch)roster=false;setPage(tab.page);}
      },tab.hint);
    }
  }
}
} // namespace battle::rts
