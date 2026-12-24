#include "game_link.hpp"
#include "council.hpp"
#include "game_report.hpp"
#include "town/siege.hpp"
#include "rts/hydrology.hpp"
#include <charconv>
#include <cstring>
#include <sstream>
#include <stdexcept>

namespace battle::rts {
namespace {
using std::format;
using report::quote;
struct LinkRequest {
  std::istringstream stream;
  explicit LinkRequest(std::string text):stream(std::move(text)){}
  template<class T>T next(){
    T value{};
    if(!(stream>>value))throw std::runtime_error("Incomplete game request");
    if constexpr(std::is_floating_point_v<T>)
      if(!std::isfinite(value))throw std::runtime_error("Invalid coordinate");
    return value;
  }
  int number(int min,int max){
    auto n=next<int>();
    if(n<min||n>max)throw std::runtime_error("Number outside game limits");
    return n;
  }
  Point point(float bound=edge){
    Point p{next<float>(),next<float>()};
    if(std::abs(p.x)>bound||std::abs(p.z)>bound)throw std::runtime_error("Outside the map");
    return p;
  }
  void finish(){
    stream>>std::ws;
    if(!stream.eof())throw std::runtime_error("Unexpected game arguments");
  }
};
std::string pair(Point p){return format("[{:.3f},{:.3f}]",p.x,p.z);}
constexpr std::string_view pages[]={"none","town","residents","contracts","market","projects","accounts",
   "inventory","clothing","help","menu","skills","fields","watch","households","trader","war","leader","orders","armoury","relations","justice","docks"};
static_assert(std::size(pages)==int(Page::Docks)+1);
constexpr std::string_view overlays[]={"none","settings","towns","result","guide"};
static_assert(std::size(overlays)==int(Overlay::Guide)+1);
}

class GameActions {
  Council& c;
  Session& s;
  Screen& screen;
  LinkRequest r;
  bool visible(const Object& o)const{
    return o.alive()&&(o.owner==s.viewer()||(!o.inside&&c.world().sight[s.viewer()].at(o.p)==2));
  }
  const Object& lookup(int id)const{
    if(!c.world().valid(id)||!visible(c.world().objects[id]))
      throw std::runtime_error("No visible object with this ID");
    return c.world().objects[id];
  }
  std::string describe(const Object& o)const{
    auto p=o.prev+(o.p-o.prev)*s.alpha;
    auto at=o.afloat?c.g.ui(screen.project(p,waterLevel+.85f)):c.project(p,mobile(o.kind)?.96f:o.radius()*.47f);
    auto result=format(R"({{"id":{},"kind":{},"name":{},"owner":{},"position":{},"screen":{},"radius":{:.2f},"hp":{},"max_hp":{})",
      o.id,int(o.kind),quote(c.objectName(o.kind)),o.owner,pair(p),pair(at*c.g.scale),o.radius(),o.hp,o.maxHp);
    if(mobile(o.kind)){
      result+=format(R"(,"task":{},"facing":{:.2f},"pace":{:.3f},"stride":{:.4f},"running":{:.3f})",
        o.owner==s.viewer()&&c.town().find(o.id)?quote(c.activity(*c.town().find(o.id),o)):quote(name(o.order.task)),o.angle,distance(o.prev,o.p)*tickRate,o.stride.phase,o.stride.run);
      auto item=[](Resource g){return g==Resource::Count?-1:int(g);};
      result+=format(R"(,"militia":{},"afloat":{},"weapon":{},"protection":{},"shield":{})",
        o.levy,o.afloat,item(o.arms.weapon),item(o.arms.coat),o.arms.shield);
      if(o.owner==s.viewer()){
        result+=format(R"(,"stones":{})",o.stones);
        int target=o.order.target;
        if(!c.world().valid(target)||!visible(c.world().objects[target]))target=0;
        result+=format(R"(,"resident":{},"target":{},"inside":{},"load":{},"goods":{})",
                       quote(c.residentName(o.id)),target,o.inside,o.load,quote(name(o.cargo)));
        if(auto resident=c.town().find(o.id)){
          auto& family=c.town().families.at(resident->family);
          result+=format(R"(,"siege_eligible":{},"siege_post":{})",siegeEligible(c.world(),*resident),siegePost(c.world(),*resident));
          result+=format(R"(,"job":{},"chosen":{},"duty":{},"family":{},"home":{},"coins":{},"pantry":{})",
            quote(name(resident->job)),quote(name(resident->choice)),quote(name(resident->post.duty)),
            family.id,family.house,family.coins,family.pantry);
          result+=format(R"(,"commandable":{},"can_train":{},"field_role":{},"directed":{},"equipping":{},"pocket":{},"hunger":{},"trust":{},"march_owed":{},"offences":{},"debt":{},"due":{},"exile_allowed":{},"journey":{},"partner":{})",
            c.canDirect(o.id),jobAllowed(Job::Watch,c.world().personSeed(o.id)),int(resident->fieldRole),
            resident->directed,resident->equipping,resident->pocket,family.hunger,family.civic.trust,resident->marchOwed,
            resident->offences,resident->debt,resident->deadline,!o.afloat&&c.town().canExile(*resident,c.world().tick),
            int(resident->trip.stage),resident->trip.partner);
        }
      }
    }else if(building(o.kind)){
      result+=format(R"(,"complete":{},"progress":{:.4f},"facing":{:.3f})",o.complete(),o.progress(),o.angle);
      if(o.owner==s.viewer())result+=format(R"(,"sheltered":{})",o.sheltered.size());
      if(o.owner==s.viewer()&&o.kind==Kind::Armoury)result+=format(R"(,"ram_ticks":{})",o.amount);
    }else if(o.owner<0)result+=format(R"(,"remaining":{})",o.amount);
    return result+"}";
  }
  std::string state()const{
    auto& cam=screen.cam;
    std::string out=format(R"({{"playing":{},"host":{},"slot":{},"width":{},"height":{},"panel":{},"overlay":{},"hud":{},"message":{},"camera":{{"position":[{:.3f},{:.3f}],"zoom":{:.2f},"heading":{},"eyes":{}}})",
      c.playing(),s.authority(),s.local,screen.w,screen.h,quote(pages[int(c.page)]),quote(overlays[int(c.overlay)]),c.hud,
      quote(s.notice>0?s.status:""),cam.target[0],cam.target[2],cam.view_height,cam.heading,screen.subject);
    out+=R"(,"lobby":)"+report::lobby(s);
    out+=R"(,"chat":[)";
    for(const auto& said:s.chat){
      if(out.back()!='[')out+=',';
      out+=format(R"({{"slot":{},"allies":{},"text":{}}})",said.slot,said.allies,quote(said.text));
    }
    out+=']';
    if(c.playing()){
      auto& w=c.world();auto& town=c.town();auto& realm=c.side();
      const auto& hero=town.hero;
      const auto& vote=s.ballot;
      out+=format(R"(,"owner":{},"hero":{{"resident":{},"outlaw":{},"camp":{},"followers":{},"food":{},"timber":{},"gold":{},"order":{}}})",
                  s.viewer(),hero.resident,hero.outlaw,hero.camp,hero.followers,hero.food,hero.wood,hero.gold,int(hero.order));
      out+=format(R"(,"clock_vote":{{"pending":{},"proposer":{},"voters":{},"yes":{},"needs_reply":{},"seconds_left":{}}})",
                  vote.pending(),vote.proposer,std::popcount(unsigned(vote.voters)),std::popcount(unsigned(vote.yes)),
                  vote.needs(s.local),s.secondsLeft());
      int armour=0;
      for(auto g:protection)armour+=town.armoury[g];
      out+=format(R"(,"swords":{},"fish":{},"armour":{},"hungry_homes":{},"famine":{})",
         town.armoury[Resource::Sword],town.balance(realm,Resource::Fish),armour,town.hungryHomes(),town.famine());
      out+=format(R"(,"finished":{},"winner":{},"tick":{},"day":{},"paused":{},"speed":{},"map":{},"bound":{},"base":{},"capital":{},"people":{},"families":{},"food":{},"wood":{},"stone":{},"gold":{},"plans":{},"site":{},"selected":[)",
         w.finished(),w.winner,w.tick,w.tick/Community::day+1,s.paused,s.speed,quote(name(w.config.map)),edge,realm.base,
         pair(realm.capital),town.adults.size(),town.families.size(),realm.stock[0],realm.stock[1],
         realm.stock[2],realm.stock[3],town.plans.size(),c.site);
      for(int id:c.selected){if(out.back()!='[')out+=',';out+=std::to_string(id);}
      out+="]";
    }
    return out+"}";
  }
  std::string objects(){
    auto group=r.next<std::string>();
    int skip=r.number(0,maxObjects),limit=r.number(1,200);
    int which=r.number(0,maxObjects);
    r.finish();
    if(which)return describe(lookup(which));
    auto& w=c.world();
    std::string out=R"({"items":[)";
    int total=0;
    auto add=[&](int id){
      const auto& o=w.objects[id];
      if(!visible(o))return;
      if(group=="own"&&o.owner!=s.viewer())return;
      if(group=="rivals"&&(o.owner<0||!w.enemy(s.viewer(),o.owner)))return;
      if(group=="residents"&&(!mobile(o.kind)||o.owner!=s.viewer()))return;
      if(group=="buildings"&&!building(o.kind))return;
      if(group=="resources"&&o.owner>=0)return;
      if(total++<skip||total>skip+limit)return;
      if(out.back()!='[')out+=',';
      out+=describe(o);
    };
    for(auto groupIds:{&w.actors,&w.structures,&w.sources})for(int id:*groupIds)add(id);
    return out+format(R"(],"total":{}}})",total);
  }
  std::string controls(){
    std::string out=R"({"buttons":[)";
    for(auto& item:c.hits){
      if(out.back()!='[')out+=',';
      out+=format(R"({{"at":{},"label":{},"hint":{},"click":{},"right_click":{}}})",
        pair(item.box.centre()*c.g.scale),quote(item.label),quote(c.english(item.hint)),bool(item.action),bool(item.context));
    }
    return out+"]}";
  }
  void order(){
    Command o;
    o.verb=Verb(r.number(0,int(Verb::Hero)));
    switch(o.verb){
    case Verb::Build: case Verb::Drop: case Verb::Evacuate: case Verb::Demolish: case Verb::Give:
      throw std::runtime_error("Use projects, contracts and the watch to manage a town");
    case Verb::Direct:throw std::runtime_error("Use look, key and pointer while in first person");
    default:break;
    }
    o.value=r.number(0,65535);o.target=r.number(0,65535);
    o.p=r.point();o.end=r.point();o.rate=r.number(0,65535);o.serial=r.number(0,1000000000);
    o.style={people::Quality(r.number(0,255)),people::Pattern(r.number(0,255)),people::Dye(r.number(0,255)),
             uint8_t(r.number(0,255)),people::Body(r.number(0,1))};
    for(int n=r.number(0,maxSelection);n>0;--n)o.ids.push_back(r.number(0,maxObjects-1));
    r.finish();
    if(o.verb==Verb::Train&&o.value!=int(Kind::Ram))throw std::runtime_error("Select trained soldiers and an armoury for a battering ram");
    if(o.verb==Verb::Possess){lookup(o.target);c.viewControl.request(o.target);return;}
    if(o.verb==Verb::Relinquish){
      if(c.viewControl.active())c.input({Signal::KeyDown,'V',{}});
      return;
    }
    // Apply the same packet checks and host-side validation as a player's command.
    wire::Writer msg(wire::Message::Order);msg.command(o);
    wire::Reader reader(msg.data);
    auto checked=reader.command();reader.finish();
    c.command(std::move(checked));
  }
  void pointer(){
    auto how=r.next<std::string>();
    auto p=r.point(7680),end=r.point(7680);
    auto edgeCheck=[&](Point xy){
      if(xy.x<0||xy.z<0||xy.x>=screen.w||xy.z>=screen.h)
        throw std::runtime_error("Outside the current game viewport");
    };
    edgeCheck(p);edgeCheck(end);
    int scroll=r.number(-8,8);
    r.finish();
    c.input({Signal::Move,0,p});
    if(how=="hover")return;
    if(how=="left_down"){c.input({Signal::LeftDown,Held::Left,p});return;}
    if(how=="left_up"){c.input({Signal::LeftUp,0,p});return;}
    if(how=="right_down"){c.input({Signal::RightDown,Held::Right,p});return;}
    if(how=="right_up"){c.input({Signal::RightUp,0,p});return;}
    if(how=="scroll"){
      for(int i=0;i<std::abs(scroll);++i)
        c.input({Signal::Wheel,scroll>0?wheelNotch:-wheelNotch,p});
      return;
    }
    if(how=="right"){
      c.input({Signal::RightDown,Held::Right,p});
      c.input({Signal::RightUp,0,p});
      return;
    }
    if(how!="click"&&how!="drag"&&how!="extend")throw std::runtime_error("Unknown pointer action");
    const int keys=how=="extend"?Held::Shift:0;
    c.input({Signal::LeftDown,keys|Held::Left,p});
    if(how=="drag")c.input({Signal::Move,Held::Left,end});
    c.input({Signal::LeftUp,keys,end});
  }

 public:
  GameActions(Council& council,std::string cmd):c(council),s(c.session),screen(c.screen),r(std::move(cmd)){}
  std::string execute(){
    auto op=r.next<std::string>();
    if(op=="state"){r.finish();return state();}
    if(op=="buttons"){r.finish();return controls();}
    if(op=="quit"){r.finish();open=false;return R"({"closing":true})";}
    if(op=="pointer"){pointer();return state();}
    if(op=="key"){
      const int v=r.number(1,255),event=r.number(0,2);r.finish();
      if(event!=2)c.input({Signal::KeyDown,v,{}});
      if(event!=2&&v==Key::Enter)c.input({Signal::Text,v,{}}); // as a window sends it
      if(event!=1)c.input({Signal::KeyUp,v,{}});
      return state();
    }
    if(op=="lobby_text"){
      if(c.playing()||s.mode!=Mode::Local||c.focus==Council::Field::None)
        throw std::runtime_error("Click the name or address field in the lobby first");
      std::string text;
      std::getline(r.stream>>std::ws,text);
      r.finish();
      const bool address=c.focus==Council::Field::Address;
      if(text.empty()||text.size()>(address?33u:18u)||
         std::any_of(text.begin(),text.end(),[](unsigned char ch){return ch<32||ch>126;}))
        throw std::runtime_error("Use a printable player name up to 18 characters or an address up to 33");
      c.replace=true;
      for(unsigned char ch:text)c.input({Signal::Text,ch,{}});
      c.input({Signal::Text,Key::Enter,{}});
      return state();
    }
    if(op=="say"){
      const bool allies=r.number(0,1)==1;
      std::string text;
      std::getline(r.stream>>std::ws,text);
      r.finish();
      if(!s.online())throw std::runtime_error("Chat needs a multiplayer match");
      if(text.empty()||text.size()>100||std::any_of(text.begin(),text.end(),[](unsigned char ch){return ch<32||ch>126;}))
        throw std::runtime_error("Write one line of up to 100 characters");
      if(allies&&!c.hasAllies())throw std::runtime_error("No allied player is here");
      s.say(std::move(text),allies);
      return state();
    }
    if(op=="overlay"){
      const auto which=Overlay(r.number(0,int(Overlay::Guide)));r.finish();
      if(which==Overlay::Result&&(!c.playing()||!c.world().finished()))throw std::runtime_error("The match is not over");
      if(c.overlay!=Overlay::None)c.closeOverlay();
      if(which!=Overlay::None)c.openOverlay(which);
      return state();
    }
    if(!c.playing())throw std::runtime_error("A running town is required");
    if(c.heroMode()&&(op=="recall"||op=="panel"||op=="select"||op=="camera"))
      throw std::runtime_error("Hero mode follows one resident. Press V for the map or B for the journal.");
    if(c.town().hero.outlaw&&(op=="council"||op=="harbour"||op=="market"||op=="family"))
      throw std::runtime_error("A band has no access to the former town's books.");
    if(op=="recall"){
      const int v='0'+r.number(1,4);r.finish();
      if(screen.subject||!c.hud)throw std::runtime_error("Return to command view with the HUD visible");
      c.input({Signal::AltDown,v,{}});
      c.input({Signal::AltUp,v,{}});
      return state();
    }
    if(op=="objects")return objects();
    if(op=="harbour"){r.finish();return report::harbour(c.world(),s.local);}
    if(op=="council"){r.finish();return report::council(c.world(),c.town(),s.local);}
    if(op=="market"){r.finish();return report::market(c.side(),c.town());}
    if(op=="family"){
      int id=r.number(1,maxObjects-1);r.finish();
      auto actor=c.town().find(id);
      if(!actor)throw std::runtime_error("Choose a resident of your own town");
      return report::family(c.town(),*actor,c.world().objects[id]);
    }
    if(op=="interaction"){
      r.finish();
      int id=screen.subject;
      if(!id||!c.world().valid(id)||!c.town().find(id)||c.town().control.resident!=id)
        throw std::runtime_error("Take control of a resident first");
      return report::interaction(c.world(),c.town(),c.world().objects[id],
                                 screen.lens.yaw,screen.lens.pitch,c.viewControl.counter(),c.viewControl.selection(),c.prefs);
    }
    if(op=="order")order();
    else if(op=="vote"){
      const int answer=r.number(-1,1);r.finish();
      if(!s.online())throw std::runtime_error("A time vote requires a multiplayer match");
      if(answer<0)s.requestNormal();
      else if(s.ballot.pending()&&s.ballot.needs(s.local))s.voteNormal(answer==1);
      else throw std::runtime_error("No outstanding request to answer");
    }
    else if(op=="clock"){
      int pause=r.number(-1,1);float speed=r.next<float>();r.finish();
      if(!s.authority())throw std::runtime_error("Only the host can change time");
      if(speed!=0&&!s.rate(speed))throw std::runtime_error("Use 0.5, 1, 2 or 4");
      if(pause!=-1)s.pause(pause==1);
    }else if(op=="panel"){
      int which=r.number(0,int(Page::Docks));r.finish();
      if(c.overlay!=Overlay::None)c.closeOverlay();
      c.hud=true;c.setPage(Page(which));
    }else if(op=="select"){
      int id=r.number(0,maxObjects-1);int extend=r.number(0,1);r.finish();
      if(id){lookup(id);c.focusObject(id,extend!=0);}
      else{c.quick=false;c.selected.clear();c.site=0;c.follow=false;}
    }else if(op=="camera"){
      int id=r.number(0,maxObjects-1);
      auto at=r.point();float zoom=r.next<float>();int heading=r.number(-1,7);
      int follow=r.number(0,1);r.finish();
      if(screen.subject)throw std::runtime_error("Return to the town camera first");
      if(id)at=lookup(id).p;
      if(follow&&(!id||!c.town().find(id)))throw std::runtime_error("Follow a resident of your town");
      if(follow)c.pick(id);
      c.follow=follow!=0;
      if(heading>=0)screen.cam.heading=heading;
      if(zoom>0)screen.cam.view_height=std::clamp(zoom,2.4f,90.f);
      c.centre(at);
    }else if(op=="look"){
      auto aim=r.point(3600);r.finish();
      if(!screen.subject)throw std::runtime_error("Enter first person first");
      c.viewControl.look(aim.x*pi/180.f,aim.z*pi/180.f);
    }else throw std::runtime_error("Unknown game action");
    return state();
  }
};

std::vector<uint8_t> GameLink::answer(Council& c,iso_engine* engine,std::string request){
  constexpr size_t prefix=sizeof(uint32_t);
  std::vector<uint8_t> response(prefix);
  auto say=[&](std::string_view body){
    response.resize(prefix);
    response.insert(response.end(),body.begin(),body.end());
  };
  try{
    if(request=="frame"){
      if(!engine)throw std::runtime_error("Restore the game window to see it");
      const auto& s=c.screen;
      const size_t size=size_t(s.w)*s.h*4;
      if(size>128u*1024*1024)throw std::runtime_error("Viewport too large");
      response.resize(prefix+8+size);
      std::memcpy(response.data()+prefix,&s.w,4);std::memcpy(response.data()+prefix+4,&s.h,4);
      if(iso_read_pixels(engine,response.data()+prefix+8,size)!=ISO_OK)
        throw std::runtime_error("Frame is not available");
    }else say(GameActions(c,std::move(request)).execute());
  }catch(const std::exception& error){
    say(format(R"({{"error":{}}})",quote(error.what())));
  }catch(...){
    say(R"({"error":"Rejected invalid order"})");
  }
  const uint32_t length=uint32_t(response.size()-prefix);
  std::memcpy(response.data(),&length,prefix);
  return response;
}
} // namespace battle::rts
