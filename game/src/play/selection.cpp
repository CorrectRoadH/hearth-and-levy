#include "council.hpp"
#include "item_art.hpp"
#include "rts/hydrology.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
struct Footprint { float x,z,height; };
Footprint bounds(const Object& o){
  using enum Kind;
  if(o.kind==Ram)return {1.05f,1.83f,2.36f};
  if(mobile(o.kind))return {std::max(o.radius(),.40f),.43f,1.85f*people::bodyScale(o.appearance)};
  if(!o.complete()&&building(o.kind)&&o.progress()<.41f)
    return {o.radius()*.82f,o.radius()*.84f,1.1f};
  switch(o.kind){
    case House:return {1.63f,1.51f,3.74f};
    case Hall:return {2.22f,1.76f,4.23f};
    case Manor:return {2.6f,2.33f,5.96f};
    case Town:return {3.31f,3.37f,6.45f};
    case Tower:return {1.16f,1.22f,6.8f};
    case Gate:return {1.84f,.44f,2.83f};
    case Wall:return {.96f,.53f,2.88f};
    case Palisade:return {.95f,.37f,2.69f};
    case Pasture:case Farm:return {o.radius()*.88f,o.radius()*.86f,.71f};
    case Tree:return {1.f,1.f,3.5f};
    case Berries:return {1.2f,1.2f,1.f};
    case Rock:case Ore:return {1.48f,1.36f,1.76f};
    default:return {o.radius()*.85f,o.radius()*.83f,3.48f};
  }
}
// Intersect the orthographic cursor ray with a footprint in local space.
// Height increases toward the camera. A roof can occlude a person, and
// an unfinished foundation cannot swallow the entire street behind it.
float rayHit(Point ray,float heading,Footprint box,float pad){
  const float sn=std::sin(heading),cs=std::cos(heading);
  float low=0,high=box.height;
  auto slab=[&](float offset,float slope,float half){
    if(std::abs(slope)<.0001f)return std::abs(offset)<=half;
    float a=(-half-offset)/slope,b=(half-offset)/slope;
    low=std::max(low,std::min(a,b));high=std::min(high,std::max(a,b));
    return high>=low;
  };
  if(!slab(ray.x*cs+ray.z*sn,1.41421356f*sn,box.x+pad))return -1;
  if(!slab(-ray.x*sn+ray.z*cs,1.41421356f*cs,box.z+pad))return -1;
  return high;
}
}
float Council::pickHeight(const Object& o)const{return bounds(o).height;}
int Council::under(Point p)const{
  const auto& w=world();
  const float metres=screen.cam.view_height/g.height;
  int pick=0;
  float closest=-1e5f;
  float heading=screen.cam.heading*pi*.25f;
  for(auto group:{&w.actors,&w.structures,&w.sources})for(auto id:*group){
    const auto& o=w.objects[id];
    if(!o.active()||(o.owner!=session.local&&w.sight[session.local].at(o.p)!=2))continue;
    Point at=mobile(o.kind)?o.prev+(o.p-o.prev)*session.alpha:o.p;
    auto delta=(p-project(at))*metres;
    const float radius=(o.kind==Kind::Ram?2.25f:o.radius()+.74f)+metres*9;
    if(std::abs(delta.x)>radius||delta.z>radius||delta.z< -radius-6.3f)continue;
    delta.z*=1.73205081f;
    auto box=bounds(o);
    const float margin=mobile(o.kind)?std::max(.07f,std::min(.41f,metres*8-.36f)):.06f;
    float y=rayHit(delta,heading-o.angle,box,margin);
    if(y<0)continue;
    const float front=heightAt(at.x,at.z)+y+(mobile(o.kind)?.125f:0);
    if(front>closest){closest=front;pick=id;}
  }
  // A click on a hull selects its wharf even when the crew is ashore.
  // Never reveal a foreign boat's home port or target a hidden passenger.
  for(const auto& boat:w.boats){
    if(boat.owner!=session.local||boat.stage==Sailing::Fitting||!w.valid(boat.port))continue;
    const auto at=boat.prev+(boat.p-boat.prev)*session.alpha;
    auto delta=(p-g.ui(screen.project(at,waterLevel)))*metres;
    delta.z*=1.73205081f;
    auto direction=boat.lastHeading+session.alpha*wrap(boat.heading-boat.lastHeading);
    float y=rayHit(delta,heading-direction,{.72f,2.12f,boat.afloat()?1.32f:.6f},std::min(.45f,metres*5.f));
    if(y>=0&&waterLevel+y>closest){closest=waterLevel+y;pick=boat.port;}
  }
  return pick;
}
void Council::focusObject(int id,bool extend){
  if(!world().valid(id))return;
  const auto& target=world().objects[id];
  if(target.kind==Kind::Ram&&target.owner==session.local){
    // The passengers are privately known to their owner. A visible
    // foreign ram remains an attack target with no exposed crew IDs.
    if(!extend)selected.clear();
    for(const auto& r:town().adults){
      if(!canDirect(r.id)||world().objects[r.id].inside!=id)continue;
      if(selected.size()<maxSelection&&std::ranges::find(selected,r.id)==selected.end())selected.push_back(r.id);
    }
    if(!selected.empty()){
      site=selected.front();
      activeGroup=-1;
      follow=false;
      setPage(Page::Orders);
      return;
    }
  }
  if(extend&&!town().find(id)&&!selected.empty())return;
  follow=false;
  pick(id,extend);
  if(world().objects[id].kind==Kind::Wharf&&world().objects[id].owner==session.local){
    portId=id;quick=false;
    setPage(Page::Docks);
    return;
  }
  setPage(Page::None);
  if(selected.size()>1){setPage(Page::Orders);return;}
  if(extend&&selected.empty()&&town().find(id)){site=0;return;}
  if(!selected.empty())site=selected.front();
  cardSide=0;
  quick=true;
  showTip=false;
}
void Council::startPlan(Kind kind,bool defer){
  drawer=-1;quick=follow=false;
  selected.clear();site=0;
  queue=defer;plan=kind;
  manoeuvre=Verb::Go;
  if(page!=Page::Projects)page=Page::None;
}

// Keep the first click focused on the world. The two most useful actions
// depend on the selected object's actual owner, role and construction stage.
void Council::selectionCard(){
  const auto& w=world();const auto& t=town();
  if(!w.valid(site)){quick=false;site=0;return;}
  const auto& o=w.objects[site];
  const bool own=o.owner==session.local;
  if(!own&&(o.inside||w.sight[session.local].at(o.p)!=2)){quick=false;site=0;return;}
  const auto& anchor=w.valid(o.inside)?w.objects[o.inside]:o;
  auto p=anchor.prev+(anchor.p-anchor.prev)*session.alpha;
  if(!mobile(anchor.kind))p=anchor.p;
  auto point=project(p,pickHeight(anchor)*.63f);
  if(point.x<0||point.x>g.width||point.z<75||point.z>g.height-84)return;
  std::string title=objectName(o.kind),detail,primary,other;
  Mark icon=Mark::House;
  Action action,second;
  float ratio=o.complete()?float(o.hp)/o.maxHp:o.progress();
  auto openPage=[this](Page target){return [this,target]{setPage(target);};};
  auto where=[this,id=o.id]{if(world().valid(id))centre(world().objects[id].p);};
  auto help=[&](std::string label){
    // A single funded shift. Never take someone away from a player,
    // an escort, an existing contract, or a physical delivery.
    int who=0;
    float nearest=1e9f;
    for(const auto& r:t.adults){
      const auto& u=w.objects[r.id];
      if(!u.active()||u.controlled()||u.kind!=Kind::Worker||u.load||r.manualUntil>w.tick||
         r.choice!=Job::Auto||r.agreement.active()||r.visit.active()||r.post.duty!=Duty::None||
         r.freeUntil>w.tick||r.fitting||t.committed(r))continue;
      float d=distance(u.p,o.p);
      if(d<nearest){nearest=d;who=r.id;}
    }
    if(who){
      primary=label;action=[this,who,id=o.id]{command({Verb::Target,0,id,{}, {who}});};
    }else{
      primary="Work & pay";action=openPage(Page::Contracts);
    }
  };
  if(!own&&o.owner>=0){
    icon=Mark::Shield;
    detail=i18n::trf("{}    {} / {} HP",i18n::tr(bandit(o.owner)?"Outlaws":name(w.faction(o.owner))),o.hp,o.maxHp);
    primary="Inspect";action=where;
    other="War council";second=openPage(Page::War);
  }else if(auto* r=t.find(o.id)){
    title=residentName(o.id);
    icon=military(o.kind)?Mark::Helmet:Mark::Person;
    const auto& f=t.families[r->family];
    detail=o.load?i18n::trf("{} {} for {}",o.load,i18n::tr(name(o.cargo)),goodsOwner(*r)):
        format("{}    {}",r->job==Job::Auto?objectName(o.kind):std::string(i18n::tr(name(r->job))),
          i18n::tr(activity(*r,o)));
    if(o.inside&&o.inside==f.house)detail=i18n::trf("At home    Household {}",f.id);
    primary="Details";action=openPage(Page::Residents);
    other="Field orders";second=openPage(Page::Orders);
  }else if(o.owner<0){
    icon=Mark::Flag;
    if(resource(o.kind)){
      detail=i18n::trf("{} left to gather",o.amount);
      if(o.kind==Kind::Ore&&!w.count(session.local,Kind::Depot,false)){
        primary="Plan mine";action=[this]{startPlan(Kind::Depot,true);};
      }else help("Send worker");
      other="Stores";second=[this]{stores(Store::Town);};
    }else{
      detail="Open to passing traders";
      primary="Trade";action=openPage(Page::Market);
      other="Trader";second=openPage(Page::Trader);
    }
    ratio=1;
  }else if(!o.complete()){
    int hands=0;
    for(const auto& worker:t.adults)hands+=worker.workplace==o.id&&worker.job==Job::Build;
    detail=i18n::trf("{}% built    {} {}",int(o.progress()*100),hands,i18n::tr(hands==1?"builder":"builders"));
    help("Send builder");
    other="Projects";second=openPage(Page::Projects);
  }else if(residence(o.kind)){
    auto family=std::ranges::find(t.families,o.id,&Family::house);
    auto* stock=t.chest(o.id);
    if(family!=t.families.end()){
      title=format("{} {}",objectName(o.kind),family->id);
      detail=i18n::trf("{} meals    {} wood    {} stored",family->pantry,family->firewood,stock?stock->used():0);
      primary="Household";action=[this,id=family->id]{openFamily(id);};
      other="Chest";second=[this,id=o.id]{stores(Store::Home,id);};
    }else{
      detail="Ready for a household";
      primary="Households";action=[this]{openFamily(0);};
      other="Projects";second=openPage(Page::Projects);
    }
  }else if(o.kind==Kind::Farm){
    detail=o.field.empty()?std::string(i18n::tr("Ready for sowing")):format("{}    {}",i18n::tr(name(o.field.planted)),
      o.field.mature(w.tick)?i18n::trf("{} to gather",o.amount):i18n::trf("{}% grown",int(o.field.growth(w.tick)*100)));
    primary="Choose crop";action=[this,id=o.id]{plot=id;setPage(Page::Fields);};
    other="Stores";second=[this]{stores(Store::Town);};
  }else if(o.kind==Kind::Town){
    icon=Mark::Castle;
    detail=i18n::trf("{} households    {} adults",t.families.size(),t.adults.size());
    primary="Overview";action=openPage(Page::Town);
    other=t.leader.resident?"Leader":"Appoint leader";second=openPage(Page::Leader);
  }else if(o.kind==Kind::Wharf){
    const auto* boat=w.skiff(o.id);
    detail=boat?i18n::trf("{} landed   /   {} fish in the boat",boat->landed,boat->cargo):std::string(i18n::tr("Available landing"));
    primary="Fishing";action=[this,id=o.id]{portId=id;setPage(Page::Docks);};
    other="Stores";second=[this]{stores(Store::Town);};
  }else if(o.kind==Kind::Armoury){
    icon=Mark::Helmet;
    detail=i18n::trf("{} swords   /   {} spears   /   {} bows",t.armoury[Resource::Sword],t.armoury[Resource::WarSpear],t.armoury[Resource::Bow]);
    primary="Armoury";action=openPage(Page::Armoury);
    other="Militia";second=openPage(Page::Orders);
  }else if(o.kind==Kind::Market){
    icon=Mark::Coin;detail=i18n::trf("{} trips    {} earned",side().trips,side().earned);
    primary="Market";action=openPage(Page::Market);other="Trader";second=openPage(Page::Trader);
  }else if(fortification(o.kind)||o.kind==Kind::Tower||o.kind==Kind::Range||o.kind==Kind::Barracks){
    icon=Mark::Shield;detail=i18n::trf("{} / {} HP",o.hp,o.maxHp);
    if(o.kind==Kind::Gate)detail+="    "+std::string(i18n::tr(o.gateOpen()?"Open":"Barred"));
    primary="Watch";action=[this]{roster=false;setPage(Page::Watch);};
    if(barrier(o.kind)){
      other="Extend";second=[this,k=o.kind]{startPlan(k,true);};
    }else{
      other=t.watch.focus==o.id?"Auto patrol":"Guard here";
      second=[this,id=o.id]{command({Verb::WatchPlan,int(WatchRule::Protect),town().watch.focus==id?0:id});};
    }
  }else{
    const bool textile=o.kind==Kind::Weaver||o.kind==Kind::Tannery||o.kind==Kind::Tailor||o.kind==Kind::Pasture;
    auto assigned=std::ranges::count(t.adults,o.id,&Resident::workplace);
    detail=i18n::trf("{} assigned    {} inside",assigned,o.sheltered.size());
    if(o.kind==Kind::Pasture)detail=i18n::trf("{} sheep    {} wool in stores",
       std::ranges::count(w.sheep,o.id,&Sheep::pen),t.textiles.stock[Resource::Wool]);
    primary="Work & pay";action=openPage(Page::Contracts);
    other=textile?"Clothing":"Market";second=openPage(textile?Page::Clothing:Page::Market);
  }

  const float wide=282,high=133;
  float gap=std::clamp(anchor.radius()*g.height/screen.cam.view_height*.78f+21,49.f,199.f);
  if(!cardSide)cardSide=point.x<g.width*.56f?1:-1;
  if(cardSide>0&&point.x+wide+gap>g.width-15)cardSide=-1;
  if(cardSide<0&&point.x-wide-gap<15)cardSide=1;
  const float x=point.x+(cardSide>0?gap:-gap-wide);
  const float bottom=x+wide>g.width-260?(formationVisible()?g.height-531:g.height-368):g.height-104;
  const float y=std::clamp(point.z-high*.5f,91.f,bottom-high);
  const float pin=cardSide>0?x:x+wide;
  const float seam=std::clamp(point.z,y+14,y+high-14);
  g.line(point,{pin,seam},dark,.92f,3);
  g.line(point,{pin,seam},gold,.95f,1.6f);
  g.disc(point,5,dark,1,false);g.disc(point,3,gold,1,false);
  panel({x,y,wide,high});
  g.mark(icon,{x+25,y+25},23,brass);
  g.text(x+46,y+25,fit(title,wide-91,Font::Button),cream,Font::Button);
  button({x+wide-35,y+11,24,24},"x",[this]{quick=false;site=0;selected.clear();follow=false;},false,"Clear selection   Esc");
  g.text(x+15,y+53,fit(detail,wide-30,Font::Body),muted,Font::Body);
  g.rect({x+15,y+71,wide-30,3},blue);
  g.rect({x+15,y+71,(wide-30)*std::clamp(ratio,0.f,1.f),3},!o.complete()?gold:ratio<.4f?red:green);
  if(auto* person=t.find(o.id);own&&person&&viewControl.supported()&&!t.committed(*person)){
    button({x+14,y+86,73,34},primary,std::move(action),true);
    button({x+92,y+86,76,34},"Orders",std::move(second),false,"Fight or change role   B");
    button({x+173,y+86,95,34},"First person",[this,id=o.id]{viewControl.request(id);},false,
           "Take over this person   V",!session.paused);
  }else{
    button({x+14,y+86,124,34},primary,std::move(action),true);
    button({x+144,y+86,124,34},other,std::move(second));
  }
}

// A single local, actionable prompt. The host still decides which shifts
// get accepted and whether there are materials to fund a foundation.
void Council::openingGoal(){
  const auto& w=world();const auto& t=town();
  if(w.finished()||side().defeated>=0||w.config.muster||t.watch.alert(w.tick)||
     w.config.map==Map::Frontier||w.tick>=4*Community::day||!selected.empty())return;
  int housed=0;
  for(const auto& f:t.families)housed+=w.valid(f.house);
  std::string title,note,call;
  Kind goal=Kind::Count;
  Mark icon=Mark::House;
  if(w.valid(side().base)&&!w.objects[side().base].complete()){
    goal=Kind::Town;title=std::string(i18n::tr("Found your town"));icon=Mark::Castle;
  }else if(housed<int(t.families.size())){
    goal=Kind::House;title=std::string(i18n::tr("Give families a home"));
    note=i18n::trf("{} of {} housed",housed,t.families.size());
  }else if(!w.count(session.local,Kind::Farm)){
    goal=Kind::Farm;title=std::string(i18n::tr("Plant the first field"));icon=Mark::Laurel;
    note=std::string(i18n::tr("Grow grain for meals"));
  }else if(!w.count(session.local,Kind::Market)){
    goal=Kind::Market;title=std::string(i18n::tr("Open a market"));icon=Mark::Coin;
    note=std::string(i18n::tr("Trade the town's surplus"));
  }else if(!t.leader.resident){
    title=std::string(i18n::tr("Choose a leader"));icon=Mark::Laurel;note=std::string(i18n::tr("Set the next town goal"));
  }else if(!w.count(session.local,Kind::Palisade)&&!w.count(session.local,Kind::Wall)){
    goal=Kind::Palisade;title=std::string(i18n::tr("Protect the approach"));icon=Mark::Shield;
    note=std::string(i18n::tr("Drag to plan a palisade"));
  }else return;
  int siteId=0;
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner==session.local&&b.alive()&&!b.complete()&&
       (b.kind==goal||(goal==Kind::House&&residence(b.kind)))){siteId=id;break;}
  }
  Action next;
  if(siteId){
    auto& b=w.objects[siteId];
    if(note.empty()||goal!=Kind::House)note=i18n::trf("{}% built",int(b.progress()*100));
    call="Locate";
    next=[this,siteId]{
      if(!world().valid(siteId))return;
      centre(world().objects[siteId].p);
      focusObject(siteId);
    };
  }else if(goal==Kind::Count){
    call="Choose";next=[this]{setPage(Page::Leader);};
  }else if(auto planned=std::ranges::find(t.plans,goal,&Proposal::kind);planned!=t.plans.end()){
    note=std::string(i18n::tr("Gathering supplies"));
    call="View";next=[this,p=planned->site]{centre(p);setPage(Page::Projects);};
  }else{
    call="Plan site";next=[this,goal]{startPlan(goal,true);};
  }
  const Box b{20,91,338,75};
  if(hideGoal){
    Box collapsed{20,91,44,44};
    panel(collapsed);
    g.mark(icon,collapsed.centre(),24);
    hit(collapsed,[this]{hideGoal=false;},title);
    return;
  }
  panel(b);g.rect({20,91,3,75},brass);
  g.mark(icon,{45,128},25,brass);
  g.text(68,113,title,cream,Font::Bold);
  g.text(68,140,note,muted,Font::Tiny);
  hit({20,91,212,75},[this]{hideGoal=true;},"Fold this suggestion");
  button({248,110,95,36},call,next,false,title);
}
} // namespace battle::rts
