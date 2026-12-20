#include "rts/app.hpp"
#include "architecture.hpp"
#include "handoff.hpp"
#include "daylight.hpp"
#include "council.hpp"
#include "map_surface.hpp"
#include "game_link.hpp"
#include "rts/woodland.hpp"
#include "rts/session.hpp"
#include "ui/i18n.hpp"
#include "base/check.hpp"
#include <charconv>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <thread>

namespace battle::rts {
namespace {
using Clock=std::chrono::steady_clock;
using game::check;
struct Options {
  Screen screen;
  Settings settings;
  bool mcp=false,smoke=false,hud=true,start=false,paused=false,host=false,delegateWar=false;
  std::string join,shot,review,lang,panel="none",name="Player";
  int port=gamePort,samples=-1,from=0,frames=0;
  float initialRate=0;
  bool loopback=false;
  Faction faction=Faction::Medieval;
  bool zoomChosen=false,headingChosen=false,panelChosen=false;
  bool aim=false,first=false,look=false,depth=false;
  int sequence=-1;
  Kind role=Kind::Count;
  LeadershipStyle leader=LeadershipStyle::Count;
  Penalty penalty=Penalty::Warning;
  TownGoal goal=TownGoal::Auto;
  int tax=0;
  Point angles{};
  Point at{};
  Options(int argc,char** argv){
    screen.cam.heading=1;screen.cam.view_height=23.f;
    bool explicitLimit=false;
    int rivals=0;
    Faction firstRival=Faction::Count;
    for(int i=1;i<argc;i++){
      std::string_view arg=argv[i];
      auto next=[&](){if(++i>=argc)throw std::runtime_error("Missing value");return std::string(argv[i]);};
      if(arg=="--screen"){auto v=next();start=v=="town";}
      else if(arg=="--hero")settings.slots[0].hero=true;
      else if(arg=="--size"){screen.w=std::stoi(next());screen.h=std::stoi(next());}
      else if(arg=="--spp")samples=std::stoi(next());
      else if(arg=="--map"){
        const auto value=next();
        settings.muster=value=="muster";
        if(value=="plains")settings.map=Map::Plains;
        else if(value=="ridge")settings.map=Map::Ridge;
        else if(value=="crossroads")settings.map=Map::Crossroads;
        else if(value=="estuary")settings.map=Map::Estuary;
        else if(value=="frontier"||settings.muster)settings.map=Map::Frontier;
        else throw std::runtime_error("Choose plains, ridge, crossroads, frontier, estuary or muster");
      }
      else if(arg=="--rivals"){
        const auto value=next();
        if(value!="1"&&value!="2"&&value!="3")
          throw std::runtime_error("Choose one, two or three local rivals");
        rivals=value.front()-'0';
      }
      else if(arg=="--rival"){
        auto value=next();
        if(value=="medieval")firstRival=Faction::Medieval;
        else if(value=="rome")firstRival=Faction::Rome;
        else if(value=="greek")firstRival=Faction::Greek;
        else if(value=="barbarian")firstRival=Faction::Barbarian;
        else throw std::runtime_error("Choose medieval, rome, greek or barbarian as a local rival");
      }
      else if(arg=="--limit"){
        const auto value=next();
        if(value!="80"&&value!="120"&&value!="200")throw std::runtime_error("Choose 80, 120 or 200 people per town");
        settings.limit=std::stoi(value);explicitLimit=true;
      }
      else if(arg=="--seed"){
        const auto value=next();
        auto result=std::from_chars(value.data(),value.data()+value.size(),settings.seed);
        if(result.ec!=std::errc{}||result.ptr!=value.data()+value.size())
          throw std::runtime_error("Use a map seed from 0 to 4294967295");
      }
      else if(arg=="--delegate")delegateWar=true;
      else if(arg=="--leader"){
        auto style=next();
        if(style=="entrust")leader=LeadershipStyle::Entrust;
        else if(style=="persuade")leader=LeadershipStyle::Persuade;
        else if(style=="reward")leader=LeadershipStyle::Reward;
        else if(style=="compel")leader=LeadershipStyle::Compel;
        else throw std::runtime_error("Choose entrust, persuade, reward or compel");
      }
      else if(arg=="--penalty"){
        auto value=next();
        if(value=="fine")penalty=Penalty::Fine;
        else if(value=="duty")penalty=Penalty::Duty;
        else if(value=="warning")penalty=Penalty::Warning;
        else throw std::runtime_error("Choose warning, fine or duty");
      }
      else if(arg=="--goal"){
        auto value=next();
        if(value=="food")goal=TownGoal::Food;
        else if(value=="housing")goal=TownGoal::Housing;
        else if(value=="defence")goal=TownGoal::Defence;
        else if(value=="trade")goal=TownGoal::Trade;
        else if(value=="auto")goal=TownGoal::Auto;
        else throw std::runtime_error("Choose auto, food, housing, defence or trade");
      }
      else if(arg=="--tax"){
        auto rate=next();
        auto result=std::from_chars(rate.data(),rate.data()+rate.size(),tax);
        if(result.ec!=std::errc{}||result.ptr!=rate.data()+rate.size()||tax<0||tax>40||tax%5)
          throw std::runtime_error("Use a wage tax in steps of five from 0 to 40");
      }
      else if(arg=="--skill-cap")settings.skills.total=std::stoi(next());
      else if(arg=="--rank-cap")settings.skills.perSkill=std::stoi(next());
      else if(arg=="--inheritance")settings.skills.chance=std::stoi(next());
      else if(arg=="--time")from=std::stoi(next());
      else if(arg=="--bench")frames=std::stoi(next());
      else if(arg=="--shot")shot=next();
      else if(arg=="--review")review=next();
      else if(arg=="--sequence")sequence=std::stoi(next());
      else if(arg=="--depth")depth=true;
      else if(arg=="--panel"){panel=next();panelChosen=true;}
      else if(arg=="--heading"){screen.cam.heading=std::stoi(next())&7;headingChosen=true;}
      else if(arg=="--zoom"){screen.cam.view_height=std::stof(next());zoomChosen=true;}
      else if(arg=="--at"){at={std::stof(next()),std::stof(next())};aim=true;}
      else if(arg=="--first-person")first=true;
      else if(arg=="--as"){
        auto value=next();
        first=true;
        if(value=="guard")role=Kind::Guard;
        else if(value=="archer")role=Kind::Bowman;
        else if(value=="worker")role=Kind::Worker;
        else if(value=="trader")role=Kind::Trader;
        else throw std::runtime_error("Choose worker, guard, archer or trader");
      }
      else if(arg=="--look"){
        angles={std::stof(next())*pi/180.f,std::stof(next())*pi/180.f};
        if(!std::isfinite(angles.x)||!std::isfinite(angles.z))throw std::runtime_error("Invalid viewing angles");
        look=true;
      }
      else if(arg=="--host")host=true;
      else if(arg=="--loopback")loopback=true;
      else if(arg=="--speed"){
        const auto value=next();
        if(value=="0.5"||value==".5")initialRate=.5f;
        else if(value=="1"||value=="2"||value=="4")initialRate=float(value[0]-'0');
        else throw std::runtime_error("Choose 0.5, 1, 2 or 4 for --speed");
      }
      else if(arg=="--port")port=std::stoi(next());
      else if(arg=="--join")join=next();
      else if(arg=="--name")name=next();
      else if(arg=="--no-hud")hud=false;
      else if(arg=="--paused")paused=true;
      else if(arg=="--smoke")smoke=true;
      else if(arg=="--mcp")mcp=true;
      else if(arg=="--lang")lang=next();
      else if(arg=="--faction"){
        auto v=next();
        if(v!="medieval"&&v!="rome"&&v!="greek")
          throw std::runtime_error("Choose medieval, rome or greek for a human player");
        faction=v=="rome"?Faction::Rome:v=="greek"?Faction::Greek:Faction::Medieval;
      }else throw std::runtime_error("Unknown town option "+std::string(arg));
    }
    if(!explicitLimit&&settings.map==Map::Frontier)settings.limit=200;
    if(start&&!host&&join.empty()&&(settings.muster||settings.map==Map::Estuary)&&!rivals)rivals=players-1;
    if(rivals){
      if(!start||host||!join.empty())throw std::runtime_error("--rivals needs a local game started with --screen town");
      configureLocalRivals(settings,rivals);
    }
    if(firstRival!=Faction::Count){
      if(host||!join.empty())throw std::runtime_error("Choose AI factions in the host lobby");
      settings.slots[1].faction=firstRival;
    }
    if(leader!=LeadershipStyle::Count&&(!start||host||!join.empty()))
      throw std::runtime_error("--leader needs a local game started with --screen town");
    if((tax||goal!=TownGoal::Auto)&&leader==LeadershipStyle::Count)
      throw std::runtime_error("A tax or goal needs an appointed --leader");
    if(penalty!=Penalty::Warning&&leader!=LeadershipStyle::Compel)
      throw std::runtime_error("Penalties need --leader compel");
    if(delegateWar&&(!start||host||!join.empty()))
      throw std::runtime_error("--delegate needs a local game started with --screen town");
    if(sequence< -1||sequence>(settings.slots[0].hero?135:108)||(sequence>=0&&review.empty()))
      throw std::runtime_error("--sequence needs --review and a start frame from 0 to 108 (135 for Hero)");
    if(!join.empty()&&initialRate)throw std::runtime_error("The host sets the match speed");
    if(loopback&&!host)throw std::runtime_error("--loopback requires --host");
    if(settings.slots[0].hero&&(leader!=LeadershipStyle::Count||delegateWar||first))
      throw std::runtime_error("Choose either --hero or a town opening");
    if(depth&&!first&&!settings.slots[0].hero)
      throw std::runtime_error("--depth requires the first-person camera");
    if(!review.empty()&&((!first&&!settings.slots[0].hero)||!smoke||!start||host||!join.empty()||paused))
      throw std::runtime_error("--review needs --screen town --smoke and --first-person or --hero in a running local town");
    if(!settings.valid()||screen.w<640||screen.h<360||screen.w>7680||screen.h>4320||!std::isfinite(screen.cam.view_height)||
       screen.cam.view_height<2||screen.cam.view_height>110||!std::isfinite(at.x)||!std::isfinite(at.z)||
       std::abs(at.x)>edge||std::abs(at.z)>edge||frames<0||samples< -1||samples>64||
       from<0||from>3600||name.empty()||name.size()>18||port<1||port>65535||(host&&!join.empty()))
      throw std::runtime_error("Invalid town option");
  }
};
std::filesystem::path assets(){
  return platform::executableDir()/"art";
}
void capture(iso_engine* engine,const Screen& s,const std::string& file){
  std::vector<uint8_t> image(size_t(s.w)*s.h*4);
  check(iso_read_pixels(engine,image.data(),image.size()));
  std::ofstream out(file,std::ios::binary);
  out.write(reinterpret_cast<char*>(image.data()),std::streamsize(image.size()));
  if(!out)throw std::runtime_error("Failed to save town frame");
}
// Offline inspection exercises the same public orders and training costs as
// an interactive town. Never create a soldier just to satisfy a camera request.
int chooseResident(Session& game,Kind role){
  const auto& w=*game.world;
  int fallback=0;
  if(w.config.muster&&(role==Kind::Guard||role==Kind::Bowman)){
    for(const auto& r:game.ledger()->adults){
      const auto& u=w.objects[r.id];
      if(u.kind==role&&r.post.duty==Duty::Field&&u.active()&&!u.load&&!r.fitting&&!r.visit.active())
        return r.id;
    }
  }
  for(const auto& r:game.ledger()->adults){
    const auto& u=w.objects[r.id];
    if(!w.valid(r.id)||r.fitting||r.visit.carrying()||(role!=Kind::Count&&role!=u.kind))continue;
    if(!u.inside&&!u.load&&!r.agreement.training())return r.id;
    if(!fallback)fallback=r.id;
  }
  return fallback;
}
void backdrop(World& w){
  using enum Kind;
  w.spawn(House,0,{0,0});
  auto& worker=w.objects[w.spawn(Worker,0,{-.33f,2.57f})];
  auto& guard=w.objects[w.spawn(Guard,0,{1.56f,2.11f})];
  worker.angle=worker.lastAngle=1.12f;
  guard.angle=guard.lastAngle=.18f;
  w.spawn(Tree,-1,{-4.8f,-2.f});
  w.spawn(Tree,-1,{-2.2f,-4.8f});
  w.spawn(Tree,-1,{4.6f,-5.5f});
  w.spawn(Berries,-1,{-3.1f,1.24f});
  w.spawn(Berries,-1,{3.5f,-.85f});
}
}
int playTown(int argc,char** argv){
  Options o(argc,argv);
  i18n::init(assets()/"lang",o.lang,o.smoke);
  auto& s=o.screen;
  bool interactive=o.smoke||(o.shot.empty()&&!o.frames);
  Window* window=interactive?windowFor(s,o.smoke):nullptr;
  if(window)platform::setWindowTitle(window,"Hearth & Levy  |  Preparing the town");
  auto begin=Clock::now();
  iso_engine_desc d=ISO_INIT(iso_engine_desc);
  if(interactive||o.first||o.settings.slots[0].hero)d.flags=ISO_ENGINE_PERSPECTIVE_PLANTS;
  d.width=s.w;d.height=s.h;d.window=platform::nativeVulkanSurface(window);
  d.log=[](void*,iso_log_level level,const char* text){
    if(level!=ISO_LOG_INFO||std::string_view(text).find("threads")!=std::string_view::npos)std::fprintf(stderr,"%s\n",text);
  };
  iso_engine* engine=nullptr;
  check(iso_engine_create(&d,&engine));
  const std::unique_ptr<iso_engine,decltype(&iso_engine_destroy)> owner(engine,iso_engine_destroy);
  iso_engine_info info=ISO_INIT(iso_engine_info);
  check(iso_engine_get_info(engine,&info));
  if((o.first||o.settings.slots[0].hero)&&!info.hardware_rays)
    throw std::runtime_error("First-person mode requires hardware ray tracing");
  Actors scene(assets(),info.hardware_rays,true);
  Daylight daylight;
  scene.samples=o.samples<0?(info.hardware_rays?2:0):o.samples;
  iso_frame frame=ISO_INIT(iso_frame);
  frame.camera=s.cam;frame.sun_elevation=.66f;frame.sun_azimuth=-2.19f;
  Landscape land(engine,frame,[]{pump();if(!open)throw std::runtime_error("Closed during load");});
  Woodland wood(land);
  Session session;
  session.settings=o.settings;
  session.settings.slots[0].name=o.name;
  session.settings.slots[0].faction=o.faction;
  Settings quiet;
  quiet.fog=false;
  World lobby(quiet,backdrop);
  if(o.host){
    session.settings.slots[1].seat=Seat::Open;
    session.host(o.port,o.smoke||o.loopback);
  }else if(!o.join.empty())session.join(o.join,o.name,o.faction);
  else if(o.start){
    if(!session.start())throw std::runtime_error(session.status);
    if(o.delegateWar)session.command({Verb::War,int(WarOrder::Delegate)});
    if(!o.settings.muster&&(o.role==Kind::Guard||o.role==Kind::Bowman)){
      const bool bow=o.role==Kind::Bowman;
      session.command({Verb::WatchPlan,int(bow?WatchRule::Archers:WatchRule::Guards),2});
      session.command({Verb::Pledge,int(bow?Job::Archer:Job::Watch),2});
      session.command({Verb::Reserve,int(Resource::Sword),3});
      session.command({Verb::Reserve,int(Resource::Wood),155});
    }
    // Setup exercises ordinary host commands, including serial checks.
    if(o.leader!=LeadershipStyle::Count){
      const auto& town=*session.ledger();
      int serial=town.leader.serial;
      auto send=[&](LeadershipOrder action,int target){
        Command c{Verb::Leadership,int(action),target};
        c.serial=serial++;
        session.command(c);
      };
      if(town.adults.empty())throw std::runtime_error("No resident available for leadership");
      send(LeadershipOrder::Appoint,town.adults.front().id);
      if(o.leader!=town.leader.style)send(LeadershipOrder::Style,int(o.leader));
      if(o.tax)send(LeadershipOrder::Tax,o.tax);
      if(o.goal!=TownGoal::Auto)send(LeadershipOrder::Goal,int(o.goal));
      if(o.penalty!=Penalty::Warning)send(LeadershipOrder::Penalty,int(o.penalty));
    }
    const int ticks=std::max(o.from*tickRate,int(o.delegateWar||o.leader!=LeadershipStyle::Count));
    for(int i=0;i<ticks&&!session.world->finished();++i)session.update(1./tickRate);
    if(o.role!=Kind::Count){
      const int deadline=o.settings.muster?session.world->tick+120*tickRate:1200*tickRate;
      while(!chooseResident(session,o.role)&&session.world->tick<deadline&&!session.world->finished())
        session.update(1./tickRate);
    }
    if(o.paused&&!o.first&&!o.settings.slots[0].hero)session.pause(true);
  }
  if(window)platform::setWindowTitle(window,"Hearth & Levy  |  Town");
  std::printf("Town ready in %.2f s\n",std::chrono::duration<double>(Clock::now()-begin).count());
  std::fflush(stdout);
  GameLink link(o.mcp);
  Handoff camera;
  const bool reviewClock=o.smoke&&(o.first||o.settings.slots[0].hero);
  Council council(session,s,o.hud,o.panel,assets()/"inventory.rgba");
  council.viewControl.configure(o.smoke?nullptr:window,info.hardware_rays!=0);
  unsigned overheadSamples=scene.samples;
  auto last=Clock::now();
  auto initial=s.cam;
  World* previous=nullptr;
  iso_crowd crowd{};
  iso_stats stats=ISO_INIT(iso_stats);
  std::vector<float> gpu;
  int warm=interactive?2:18;
  double wall=0;
  for(int frameId=-warm;open&&(interactive||frameId<std::max(1,o.frames));++frameId){
    auto now=Clock::now();
    double dt=interactive?std::clamp(std::chrono::duration<double>(now-last).count(),0.,.24):o.frames?1./60:0.;
    if(reviewClock)dt=1./60;
    last=now;
    if(interactive){
      if(o.smoke&&frameId>=0)council.smoke(window,frameId);
      pump();
      int cw=0,ch=0;
      if(platform::windowClientSize(window,cw,ch)&&(s.w!=cw||s.h!=ch)){
        s.w=cw;s.h=ch;
        check(iso_engine_resize(engine,s.w,s.h));
      }
      for(auto& e:events)council.input(e);
      events.clear();
    }
    session.update(o.smoke&&!reviewClock?tickSeconds:dt);
    if(window&&platform::windowMinimized(window)){
      link.poll(council,nullptr);
      std::this_thread::sleep_for(std::chrono::milliseconds(12));
      continue;
    }
    bool playing=session.world&&session.ledger()&&(session.authority()||session.verified);
    World& world=playing?*session.world:lobby;
    int local=playing?session.viewer():0;
    if(previous!=&world){
      previous=&world;
      // Advance the clock once, on the authority. Pre-roll and review tools
      // still sample in simulation time and do not multiply a fixed tick.
      if(playing&&session.authority()&&o.initialRate)session.rate(o.initialRate);
      wood.reset();scene.reset();camera.reset();council.enter(playing);
      Point focus=playing?world.sides[local].capital:Point{-1.45f,1.57f};
      const bool hero=playing&&session.settings.slots[session.local].hero;
      const auto field=playing&&!hero?council.fieldOpening(!o.panelChosen||o.panel=="none"):std::nullopt;
      if(field){
        focus=*field*.70f;
      }else if(playing&&o.hud&&o.panel!="none"){
        float a=initial.heading*pi*.25f;
        focus=focus-Point{std::cos(a),-std::sin(a)}*(initial.view_height*.166f);
      }
      if(hero&&world.valid(session.ledger()->hero.resident))focus=world.objects[session.ledger()->hero.resident].p;
      if(o.aim&&playing)focus=o.at;
      s.cam.target[0]=focus.x;s.cam.target[2]=focus.z;
      s.cam.heading=field&&!o.headingChosen?0:playing?initial.heading:1;
      s.cam.view_height=field&&!o.zoomChosen?27.f:playing?initial.view_height:7.6f;
      if(playing&&(o.first||(hero&&!session.paused&&session.ledger()->hero.resident))){
        const int id=hero?session.ledger()->hero.resident:chooseResident(session,o.role);
        if(!id)throw std::runtime_error("No available resident of that role");
        council.viewControl.request(id);
        if(o.look)council.viewControl.look(o.angles.x,o.angles.z);
        if(session.mode==Mode::Local){
          session.update(1./tickRate);
          if(info.hardware_rays&&!session.ledger()->control.resident)
            throw std::runtime_error("Takeover failed. "+session.status);
          if(o.paused)session.pause(true);
        }
      }
    }
    council.move(float(dt));
    if(!playing)lobby.tick=int(std::chrono::duration<double>(now-begin).count()*tickRate);
    float alpha=playing?session.alpha:1.f;
    const Point focus{float(s.cam.target[0]),float(s.cam.target[2])};
    s.cam.target[1]=playing?mapSurface(world.config,focus)+1.4f:heightAt(focus.x,focus.z)+1.83f;
    auto picture=interactive&&playing?camera.frame(world,local,s,alpha,float(dt)):s;
    if(picture.subject)land.focus(float(picture.lens.eye[0]),float(picture.lens.eye[2]));
    else land.focus(float(picture.cam.target[0]),float(picture.cam.target[2]));
    wood.update(world,alpha,local);
    frame.camera=picture.cam;
    frame.time=(world.tick+alpha)*tickSeconds;
    scene.samples=picture.subject?(o.samples>0?unsigned(o.samples):3u):overheadSamples;
    scene.draw(world,local,alpha,picture,council.selected,session.ledger());
    Architecture::draw(scene,world,local,picture,alpha);
    crowd=scene.finish();
    frame.crowd=&crowd;
    scene.perspective(picture,frame);
    daylight.apply(frame,Architecture::assets(scene),playing?world.tick:-1);
    iso_overlay overlay=council.draw(camera.moving()?&picture:nullptr);
    frame.debug_view=o.depth&&picture.subject?6u:0u;
    frame.overlay=frame.debug_view?nullptr:&overlay;
    check(iso_render(engine,&frame,nullptr));
    check(iso_get_stats(engine,&stats));
    link.poll(council,engine);
    if(!o.review.empty()&&frameId>=0){
      constexpr int marks[]{0,14,40,58,76,93,104,109,116,122,128,139,164,175,181,186,204,216};
      const bool selected=o.sequence<0?std::ranges::find(marks,frameId)!=std::end(marks):
          frameId>=o.sequence&&frameId<o.sequence+60;
      if(selected)
        capture(engine,s,o.review+"-"+std::to_string(frameId)+".rgba");
    }
    if(frameId>=0&&(o.frames||gpu.empty()||(o.smoke&&o.first&&frameId<168))){
      wall+=std::chrono::duration<double>(Clock::now()-now).count();
      gpu.push_back(stats.gpu_milliseconds);
    }
    if(o.smoke&&council.smokeComplete)break;
  }
  if(!o.shot.empty())capture(engine,s,o.shot);
  if(s.subject)std::printf("Hardware perspective, resident %d, eye %.2f %.2f %.2f, yaw %.1f pitch %.1f\n",
    s.subject,s.lens.eye[0],s.lens.eye[1],s.lens.eye[2],s.lens.yaw*180/pi,s.lens.pitch*180/pi);
  if(!gpu.empty()){
    std::ranges::sort(gpu);
    int residents=0;
    if(session.world)for(const auto& obj:session.world->objects)
      if(obj.id&&obj.alive()&&mobile(obj.kind)&&obj.kind!=Kind::Ram)++residents;
    std::printf("%dx%d zoom %.2f heading %d, %d residents, %u rigs, %u pieces, %u spp, tick %d, %zu frames, %.2f ms mean, GPU %.2f median %.2f p95 ms\n",
      s.w,s.h,s.cam.view_height,s.cam.heading,residents,crowd.count,crowd.piece_count,scene.samples,
      session.world?session.world->tick:0,gpu.size(),wall*1000/gpu.size(),gpu[gpu.size()/2],gpu[gpu.size()*95/100]);
  }
  return 0;
}
} // namespace battle::rts
