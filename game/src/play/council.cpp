#include "council.hpp"
#include "people/model.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
Council::Council(Session& match,Screen& s,bool visible,std::string_view start,const std::filesystem::path& portraits):
  viewControl(match,s),hud(visible),session(match),screen(s),g(portraits),nickname(match.settings.slots[0].name){
  g.begin(s);
  if(match.mode==Mode::Local)localRivals=match.settings.muster?players-1:std::clamp(match.settings.count()-1,1,players-1);
  limitChosen=match.settings.limit!=(match.settings.map==Map::Frontier?200:120);
  if(start=="people"||start=="residents")page=Page::Residents;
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
  showTip=false;
  for(auto& group:controlGroups)group.clear();
  activeGroup=-1;
  selected.clear();inspected=site=index=ledgerPage=0;plan=Kind::Count;
  focus=Field::None;
  manoeuvre=Verb::Go;
  familyPage=rosterPage=0;
  if(!match){familyId=0;showCivic=false;}
  hits.clear();surfaces.clear();map={};follow=drag=pan=mapDrag=false;
  keys.fill(false);
  bag.menu={};bag.building=bag.offset=plot=fittingResident=0;
  if(match&&page==Page::Residents&&!town().adults.empty())pick(town().adults[0].id);
  if(!match&&session.mode==Mode::Host)addresses=localAddresses();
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
    case Kind::Town:return "Town centre";
    case Kind::Ore:return "Ore seam";
    case Kind::Depot:return "Mine";
    case Kind::Forge:return "Smithy";
    case Kind::Count:return "None";
    default:return std::string(name(k,world().config.slots[session.local].faction));
  }
}
std::string Council::fit(std::string text,float width,Font font)const{
  if(g.length(text,font)<=width)return text;
  width-=g.length("...",font);
  while(!text.empty()&&g.length(text,font)>width)text.pop_back();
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
  auto f=g.length(txt,Font::Bold)>b.w-9?Font::Tiny:Font::Bold;
  g.text(b.centre().x,b.centre().z,txt,!enabled?dim:active?dark:cream,f,Aln::Middle);
  hit(b,enabled?std::move(cb):Action{},hint,enabled?std::move(context):Action{});
}
void Council::heading(std::string_view title,Mark mark,float height){
  panel({20,96,394,height});
  g.mark(mark,{51,131},30,gold);
  g.text(79,132,title,cream,Font::Heading);
  button({364,116,30,30},"x",[this]{setPage(Page::None);},false,"Close this panel");
  divider(164);
}
void Council::divider(float y){g.rect({42,y,350,1},line,.57f);}
void Council::label(float y,std::string_view what,std::string_view value,Colour c){
  g.text(42,y,what,muted);
  g.text(391,y,value,c,Font::Bold,Aln::Right);
}
void Council::stepper(Box b,std::string_view value,Action minus,Action plus){
  button({b.x,b.y,30,b.h},"-",std::move(minus));
  button({b.x+b.w-30,b.y,30,b.h},"+",std::move(plus));
  g.text(b.centre().x,b.centre().z,value,cream,Font::Bold,Aln::Middle);
}
void Council::top(){
  auto& t=town();
  auto& w=world();
  float width=g.width;
  panel({20,16,width-40,64});
  auto faction=w.config.slots[session.local].faction;
  g.mark(faction==Faction::Medieval?Mark::Castle:faction==Faction::Rome?Mark::Eagle:Mark::Helmet,{53,47},36);
  g.label(85,34,session.online()?(session.authority()?"HOST":"GUEST"):"LOCAL");
  g.text(84,57,name(faction),cream,Font::Button);
  hit({20,16,174,64},[this]{centre(side().capital);},"Return to the town centre   Home");
  float stride=(width-546)/7.f;
  int count=int(t.adults.size());
  for(auto& f:t.families)count+=int(f.children.size());
  for(int i=0;i<7;++i){
    float x=203+i*stride;
    g.rect({x,30,1,37},line,.66f);
    bool pop=i==6;
    Resource item=pop?Resource::Gold:Resource(i);
    static constexpr const char* titles[]{"FOOD","WOOD","STONE","COINS","ORE","ARMOUR","PEOPLE"};
    g.label(x+17,33,titles[i],brass);
    int units=pop?count:t.balance(side(),item);
    g.text(x+16,57,pop?format("{} / {}",units,w.config.limit):std::to_string(units),
           !pop&&t.market.wanted[item]?gold:cream,Font::Button);
    if(!pop&&t.market.wanted[item])g.text(x+stride-14,57,format("-{}",t.market.wanted[item]),red,Font::Tiny,Aln::Right);
    hit({x,21,stride,54},[this,pop,item]{
      if(pop)openFamily(0);
      else if(item==Resource::Kit)setPage(Page::Watch);
      else{good=item==Resource::Gold?Resource::Wood:item;setPage(item==Resource::Gold?Page::Accounts:Page::Market);}
    },pop?"Adults and children   View households":item==Resource::Kit?"Watch strength, patrols and armour   G":item==Resource::Gold?"Spendable treasury after wages and trade   View accounts":
        "Public stock and outstanding demand   View market");
  }
  int minutes=(360+(w.tick%Community::day)*1440/Community::day)%1440;
  float x=width-337;
  g.rect({x,30,1,37},line,.6f);
  g.label(x+17,33,format("DAY {}",1+w.tick/Community::day));
  g.text(x+16,57,format("{:02}:{:02}",minutes/60,minutes%60),cream,Font::Button);
  x+=103;
  button({x,29,78,37},session.paused?"Resume":"Pause",[this]{session.pause(!session.paused);},
         session.paused,"Only the host controls time   Space",session.authority());
  button({x+84,29,49,37},session.authority()?format("{}x",int(session.speed)):"Live",
    [this]{session.speed=session.speed==1?2.f:session.speed==2?4.f:1.f;},false,"Change host speed",session.authority());
  button({x+139,29,60,37},"Menu",[this]{setPage(Page::Menu);});
}
void Council::bar(){
  static constexpr const char* labels[]{"Town","Residents","Contracts","Market","Projects","Accounts","Inventory","Clothing","Help"};
  constexpr int count=int(std::size(labels));
  float w=std::clamp((g.width-527)/count-6,91.f,122.f),h=47,y=g.height-74;
  float total=count*w+(count-1)*6,x=(g.width-total)*.5f;
  panel({x-10,y-10,total+20,h+20});
  for(int i=0;i<count;i++){
    Page next=Page(i+1);
    button({x+i*(w+6),y,w,h},labels[i],[this,next]{setPage(page==next?Page::None:next);},page==next,
      format("{}   {}",labels[i],i+1));
  }
}
void Council::tip(){
  if(!showTip)return;
  if(bag.menu.active()&&!bag.popover.has(mouse))return;
  for(auto it=hits.rbegin();it!=hits.rend();++it){
    if(!it->box.has(mouse))continue;
    if(it->hint.empty())return;
    auto& msg=it->hint;
    const auto font=g.length(msg,Font::Body)+46>g.width?Font::Tiny:Font::Body;
    float width=std::min(g.length(msg,font)+30.f,g.width-16.f);
    float x=std::clamp(mouse.x-width*.48f,8.f,g.width-width-8),y=mouse.z>85?mouse.z-50:mouse.z+27;
    g.panel({x,y,width,35});
    g.text(x+15,y+17,fit(msg,g.width-46,font),cream,font);
    return;
  }
}
void Council::status(){
  std::string text;
  bool council=false;
  if(session.notice>0)text=session.status;
  if(playing()&&text.empty()){
    if(world().finished())text=world().winner==players?"Draw":
        world().winner==world().config.slots[session.local].team?"Victory":"Defeat";
    else if(manoeuvre!=Verb::Go)text=manoeuvre==Verb::Patrol?"Choose a patrol point     /     Esc to cancel":"Choose where to advance     /     Esc to cancel";
    else if(plan==Kind::Wall)text="Drag a wall   /   Shift to continue   /   Right click to cancel";
    else if(plan!=Kind::Count)text=format("{}   /   Left click to place   /   Right click to cancel",objectName(plan));
    else if(side().defeated>=0)text="Your town has fallen";
    else if(session.paused)text="Paused by host";
    else if(page!=Page::War&&!(text=warNotice()).empty())council=true;
    else if(town().watch.alert(world().tick))text=town().watch.hostiles?"Enemies sighted   /   G to inspect the watch":"Watch on alert   /   G to inspect";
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
iso_overlay Council::draw(){
  if(!hud||page!=Page::War||viewControl.active()||!playing())offer={};
  g.begin(screen);
  surfaces.clear();hits.clear();map={};
  if(playing()){
    if(viewControl.active()){
      if(hud)eyeHud();
      return g.finish();
    }
    if(world().config.fog)g.fog(screen,world().sight[session.local].tiles.data(),Vision::side);
    if(hud){
      markers();top();bar();mapView();
      switch(page){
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
      status();
    }
  }else{
    lobby();status();
  }
  tip();
  return g.finish();
}
} // namespace battle::rts
