#include "rts/app.hpp"
#include "architecture.hpp"
#include "council.hpp"
#include "rts/woodland.hpp"
#include "rts/session.hpp"
#include "base/check.hpp"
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
  SkillRules skills;
  bool smoke=false,hud=true,start=false,paused=false,host=false;
  std::string join,shot,panel="town",name="Player";
  int port=gamePort,samples=-1,from=0,frames=0;
  Faction faction=Faction::Medieval;
  bool aim=false;
  Point at{};
  Options(int argc,char** argv){
    screen.cam.heading=1;screen.cam.view_height=23.f;
    for(int i=1;i<argc;i++){
      std::string_view arg=argv[i];
      auto next=[&](){if(++i>=argc)throw std::runtime_error("Missing value");return std::string(argv[i]);};
      if(arg=="--screen"){auto v=next();start=v=="town";}
      else if(arg=="--size"){screen.w=std::stoi(next());screen.h=std::stoi(next());}
      else if(arg=="--spp")samples=std::stoi(next());
      else if(arg=="--skill-cap")skills.total=std::stoi(next());
      else if(arg=="--rank-cap")skills.perSkill=std::stoi(next());
      else if(arg=="--inheritance")skills.chance=std::stoi(next());
      else if(arg=="--time")from=std::stoi(next());
      else if(arg=="--bench")frames=std::stoi(next());
      else if(arg=="--shot")shot=next();
      else if(arg=="--panel")panel=next();
      else if(arg=="--heading")screen.cam.heading=std::stoi(next())&7;
      else if(arg=="--zoom")screen.cam.view_height=std::stof(next());
      else if(arg=="--at"){at={std::stof(next()),std::stof(next())};aim=true;}
      else if(arg=="--host")host=true;
      else if(arg=="--port")port=std::stoi(next());
      else if(arg=="--join")join=next();
      else if(arg=="--name")name=next();
      else if(arg=="--no-hud")hud=false;
      else if(arg=="--paused")paused=true;
      else if(arg=="--smoke")smoke=true;
      else if(arg=="--faction"){
        auto v=next();faction=v=="rome"?Faction::Rome:v=="greek"?Faction::Greek:Faction::Medieval;
      }else throw std::runtime_error("Unknown town option "+std::string(arg));
    }
    if(!skills.valid()||screen.w<640||screen.h<360||screen.w>7680||screen.h>4320||!std::isfinite(screen.cam.view_height)||
       screen.cam.view_height<2||screen.cam.view_height>110||!std::isfinite(at.x)||!std::isfinite(at.z)||
       std::abs(at.x)>edge||std::abs(at.z)>edge||frames<0||samples< -1||samples>64||
       from<0||from>3600||name.empty()||name.size()>18||port<1||port>65535||(host&&!join.empty()))
      throw std::runtime_error("Invalid town option");
  }
};
std::filesystem::path assets(){
  wchar_t path[32768]{};
  GetModuleFileNameW(nullptr,path,32768);
  return std::filesystem::path(path).parent_path()/"art";
}
void capture(iso_engine* engine,const Screen& s,const std::string& file){
  std::vector<uint8_t> image(size_t(s.w)*s.h*4);
  check(iso_read_pixels(engine,image.data(),image.size()));
  std::ofstream out(file,std::ios::binary);
  out.write(reinterpret_cast<char*>(image.data()),std::streamsize(image.size()));
  if(!out)throw std::runtime_error("Failed to save town frame");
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
  auto& s=o.screen;
  bool interactive=o.smoke||(o.shot.empty()&&!o.frames);
  HWND window=interactive?windowFor(s,o.smoke):nullptr;
  if(window)SetWindowTextW(window,L"iso-battle | Preparing the town");
  auto begin=Clock::now();
  iso_engine_desc d=ISO_INIT(iso_engine_desc);
  d.width=s.w;d.height=s.h;d.window=window;
  d.log=[](void*,iso_log_level level,const char* text){
    if(level!=ISO_LOG_INFO||std::string_view(text).find("threads")!=std::string_view::npos)std::fprintf(stderr,"%s\n",text);
  };
  iso_engine* engine=nullptr;
  check(iso_engine_create(&d,&engine));
  const std::unique_ptr<iso_engine,decltype(&iso_engine_destroy)> owner(engine,iso_engine_destroy);
  iso_engine_info info=ISO_INIT(iso_engine_info);
  check(iso_engine_get_info(engine,&info));
  Actors scene(assets(),info.hardware_rays,true);
  scene.samples=o.samples<0?(info.hardware_rays?2:0):o.samples;
  iso_frame frame=ISO_INIT(iso_frame);
  frame.camera=s.cam;frame.sun_elevation=.66f;frame.sun_azimuth=-2.19f;
  Landscape land(engine,frame,[]{pump();if(!open)throw std::runtime_error("Closed during load");});
  Woodland wood(land);
  Session session;
  session.settings.skills=o.skills;
  session.settings.slots[0].name=o.name;
  session.settings.slots[0].faction=o.faction;
  Settings quiet;
  quiet.fog=false;
  World lobby(quiet,backdrop);
  if(o.host){
    session.settings.slots[1].seat=Seat::Open;
    session.host(o.port);
  }else if(!o.join.empty())session.join(o.join,o.name,o.faction);
  else if(o.start){
    if(!session.start())throw std::runtime_error(session.status);
    for(int i=0;i<o.from*tickRate&&!session.world->finished();++i)session.update(1./tickRate);
    if(o.paused)session.pause(true);
  }
  if(window)SetWindowTextW(window,L"iso-battle | Town");
  std::printf("Town ready in %.2f s\n",std::chrono::duration<double>(Clock::now()-begin).count());
  std::fflush(stdout);
  Council council(session,s,o.hud,o.panel,assets()/"inventory.rgba");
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
    last=now;
    if(interactive){
      if(o.smoke&&frameId>=0)council.smoke(window,frameId);
      pump();
      RECT box{};
      GetClientRect(window,&box);
      if(box.right>0&&box.bottom>0&&(s.w!=box.right||s.h!=box.bottom)){
        s.w=box.right;s.h=box.bottom;
        check(iso_engine_resize(engine,s.w,s.h));
      }
      for(auto& e:events)council.input(e);
      events.clear();
    }
    session.update(o.smoke?tickSeconds:dt);
    if(window&&IsIconic(window)){
      std::this_thread::sleep_for(std::chrono::milliseconds(12));
      continue;
    }
    bool playing=session.world&&session.ledger()&&(session.authority()||session.verified);
    World& world=playing?*session.world:lobby;
    int local=playing?session.local:0;
    if(previous!=&world){
      previous=&world;
      wood.reset();scene.reset();council.enter(playing);
      Point focus=playing?world.sides[local].capital:Point{-1.45f,1.57f};
      if(playing&&o.hud&&o.panel!="none"){
        float a=initial.heading*pi*.25f;
        focus=focus-Point{std::cos(a),-std::sin(a)}*(initial.view_height*.166f);
      }
      if(o.aim&&playing)focus=o.at;
      s.cam.target[0]=focus.x;s.cam.target[2]=focus.z;
      s.cam.heading=playing?initial.heading:1;
      s.cam.view_height=playing?initial.view_height:7.6f;
    }
    council.move(float(dt));
    if(!playing)lobby.tick=int(std::chrono::duration<double>(now-begin).count()*tickRate);
    float alpha=playing?session.alpha:1.f;
    wood.update(world,alpha,local);
    s.cam.target[1]=heightAt(float(s.cam.target[0]),float(s.cam.target[2]))+(playing?1.4f:1.83f);
    float phase=float(world.tick%Community::day)/Community::day*2*pi;
    frame.sun_elevation=playing?.47f+.36f*std::sin(phase):.666f;
    frame.sun_azimuth=playing?-2.19f+.68f*std::cos(phase):-2.189f;
    frame.camera=s.cam;
    frame.time=(world.tick+alpha)*tickSeconds;
    scene.draw(world,local,alpha,s,council.selected);
    Architecture::draw(scene,world,local,s,alpha);
    crowd=scene.finish();
    frame.crowd=&crowd;
    iso_overlay overlay=council.draw();
    frame.overlay=&overlay;
    check(iso_render(engine,&frame,nullptr));
    check(iso_get_stats(engine,&stats));
    if(frameId>=0&&(o.frames||gpu.empty())){
      wall+=std::chrono::duration<double>(Clock::now()-now).count();
      gpu.push_back(stats.gpu_milliseconds);
    }
    if(o.smoke&&council.smokeComplete)break;
  }
  if(!o.shot.empty())capture(engine,s,o.shot);
  if(!gpu.empty()){
    std::ranges::sort(gpu);
    std::printf("%dx%d zoom %.2f heading %d, %u visible figures, %u pieces, %u spp, tick %d, %zu frames, %.2f ms mean, GPU %.2f median %.2f p95 ms\n",
      s.w,s.h,s.cam.view_height,s.cam.heading,crowd.count,crowd.piece_count,scene.samples,
      session.world?session.world->tick:0,gpu.size(),wall*1000/gpu.size(),gpu[gpu.size()/2],gpu[gpu.size()*95/100]);
  }
  return 0;
}
} // namespace battle::rts
