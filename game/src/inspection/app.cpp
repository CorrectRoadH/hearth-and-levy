#include "rts/app.hpp"
#include "rts/actors.hpp"
#include "play/architecture.hpp"
#include "town/community.hpp"
#include "fitting.hpp"
#include "review.hpp"
#include "rts/woodland.hpp"

#include "base/check.hpp"
#include "platform/system.hpp"
#include "ui/i18n.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <numeric>

namespace battle::rts {
namespace {
using Timer=std::chrono::steady_clock;
using game::check;
double seconds(Timer::time_point time){return std::chrono::duration<double>(Timer::now()-time).count();}
struct Options {
  Screen viewport{};
  int body=-1,outfit=-1,weapon=-1,shield=-1,gloves=-1;
  int samples=-1,bench=0,heading=-1,activity=0,variant=0;
  bool variants=false;
  float start=0,zoom=0;
  Point at{};
  std::string shot,screen,review,clip="cut-right",model="house",lang="en";
  bool fallsOnly=false,smoke=false,validate=false,aim=false,hud=true,paused=false,pan=false;
  Faction faction=Faction::Medieval;
  Options(int argc,char** argv){
    viewport.w=1600;viewport.h=900;
    for(int i=1;i<argc;i++){
      std::string_view arg=argv[i];
      auto next=[&](){if(++i>=argc)throw std::runtime_error("Missing argument");return std::string(argv[i]);};
      if(arg=="--size"){viewport.w=std::stoi(next());viewport.h=std::stoi(next());}
      else if(arg=="--smoke")smoke=true;
      else if(arg=="--validate")validate=true;
      else if(arg=="--review")review=next();
      else if(arg=="--review-falls"){review=next();fallsOnly=true;}
      else if(arg=="--shot")shot=next();
      else if(arg=="--screen")screen=next();
      else if(arg=="--lang")lang=next();
      else if(arg=="--model")model=next();
      else if(arg=="--variant")variant=std::stoi(next());
      else if(arg=="--variants")variants=true;
      else if(arg=="--clip")clip=next();
      else if(arg=="--body"){auto who=next();
        if(who!="male"&&who!="female")throw std::runtime_error("Body must be male or female");
        body=who=="female";
      }
      else if(arg=="--weapon")weapon=std::stoi(next());
      else if(arg=="--shield")shield=std::stoi(next());
      else if(arg=="--gloves")gloves=std::stoi(next());
      else if(arg=="--outfit")outfit=std::stoi(next());
      else if(arg=="--bench")bench=std::stoi(next());
      else if(arg=="--time")start=std::stof(next());
      else if(arg=="--spp")samples=std::stoi(next());
      else if(arg=="--zoom")zoom=std::stof(next());
      else if(arg=="--heading")heading=std::stoi(next())&7;
      else if(arg=="--at"){aim=true;at={std::stof(next()),std::stof(next())};}
      else if(arg=="--no-hud")hud=false;
      else if(arg=="--paused")paused=true;
      else if(arg=="--pan")pan=true;
      else if(arg=="--activity"){activity=std::stoi(next());pan=true;}
      else if(arg=="--faction"){auto value=next();
        faction=value=="rome"?Faction::Rome:value=="greek"?Faction::Greek:Faction::Medieval;
      }else throw std::runtime_error("Unknown option "+std::string(arg));
    }
    if(screen!="tailoring"&&screen!="architecture"&&screen!="wardrobe"&&screen!="motion"&&screen!="company"&&screen!="clash"&&screen!="harvest")
        throw std::runtime_error("Unknown character scene");
    if(heading<0)heading=screen=="clash"?1:0;
    if(viewport.w<640||viewport.h<360||viewport.w>7680||viewport.h>4320||samples>64||samples< -1||
      start<0||start>3600||!std::isfinite(start)||!std::isfinite(zoom)||
      !std::isfinite(at.x)||!std::isfinite(at.z)||bench<0||zoom<0||zoom>119||outfit< -1||outfit>9||variant<0||variant>2||activity<0||activity>7||
      weapon< -1||weapon>6||shield< -1||shield>4||gloves< -1||gloves>2)
      throw std::runtime_error("Invalid character scene options");
  }
};
void screenshot(iso_engine* engine,const Screen& s,const std::string& path){
  std::vector<uint8_t> image(size_t(s.w)*s.h*4);
  check(iso_read_pixels(engine,image.data(),image.size()));
  std::ofstream out(path,std::ios::binary);
  out.write(reinterpret_cast<char*>(image.data()),std::streamsize(image.size()));
  if(!out)throw std::runtime_error("Failed to save frame.");
}
void home(Screen& s,Point p,float zoom=25.f,int heading=0){
  s.cam.target[0]=p.x;
  s.cam.target[2]=p.z;
  s.cam.view_height=zoom;s.cam.heading=heading;
}
}

int inspectCharacters(int argc,char** argv){
  Options o(argc,argv);
  auto& s=o.viewport;
  i18n::open(platform::installDirectory()/"art"/"lang");
  if(!i18n::select(o.lang))throw std::runtime_error("There is no translation into "+o.lang);
  const bool fitting=o.screen=="wardrobe"||o.screen=="tailoring";
  std::unique_ptr<MotionPlayer> player;
  if(o.screen=="motion"){
    player=std::make_unique<MotionPlayer>(o.clip,o.paused,o.start);
    player->hud=o.hud;player->zoom=o.zoom;
  }

  const bool interactive=o.review.empty() && (o.smoke||(o.shot.empty() && !o.bench));
  std::unique_ptr<Window> window;
  if(interactive){
    window=std::make_unique<Window>(Window::Options{s.w,s.h,o.smoke});
    s.w=window->size().w;s.h=window->size().h;
  }
  auto before=Timer::now();
  iso_engine_desc d=ISO_INIT(iso_engine_desc);
  d.width=s.w;d.height=s.h;d.window=window?window->surface():nullptr;
  if(o.validate)d.flags=ISO_ENGINE_VALIDATE;
  d.log=[](void*,iso_log_level level,const char* text){
    if(level!=ISO_LOG_INFO||std::string_view(text).find("threads")!=std::string_view::npos)
      std::fprintf(stderr,"%s\n",text);
  };
  iso_engine* engine=nullptr;check(iso_engine_create(&d,&engine));
  const std::unique_ptr<iso_engine,decltype(&iso_engine_destroy)> owner(engine,iso_engine_destroy);
  iso_engine_info device=ISO_INIT(iso_engine_info);check(iso_engine_get_info(engine,&device));
  const bool architecture=o.screen=="architecture";
  Actors scene(platform::installDirectory()/"art",device.hardware_rays,architecture);
  if(o.samples>=0)scene.samples=unsigned(o.samples);
  Settings settings;
  settings.fog=false;
  settings.slots[0].faction=o.faction;
  settings.slots[1].faction=Faction((int(o.faction)+1)%3);
  // Set up two out-of-frame bases to let the ordinary simulation handle
  // targeting, work orders and victory without loading a town model.
  World world(settings,[](World& w){
    for(int i=0;i<players;++i){
      auto& side=w.sides[i];
      if(i>=2){side.defeated=0;continue;}
      side.capital={i?56.f:-56.f,0};
      side.base=w.spawn(Kind::Town,i,side.capital);
    }
  });
  std::unique_ptr<Fitting> studio;
  if(fitting){
    studio=std::make_unique<Fitting>();
    studio->tailoring=o.screen=="tailoring";
    if(studio->tailoring&&o.outfit<0)o.outfit=2;
    studio->activity=o.activity;
    studio->row=o.body;studio->select(o.outfit);studio->moving=o.pan;
    studio->hud=o.hud;studio->zoom=o.zoom;s.cam.heading=o.heading;
    if(o.weapon>=0){
      studio->current.gear.weapon=people::Weapon(o.weapon);
      studio->current.action=o.weapon==2?people::Action::Fell:o.weapon==5?people::Action::Mine:
        o.weapon==6?people::Action::Build:people::Action::Ready;
    }
    if(o.shield>=0)studio->current.gear.shield=people::Shield(o.shield);
    if(o.gloves>=0)studio->current.clothes.gloves=people::Gloves(o.gloves);
    studio->camera(s);
  }
  iso_frame frame=ISO_INIT(iso_frame);
  frame.camera=s.cam;
  frame.sun_elevation=.609f;frame.sun_azimuth=-2.163f;
  Landscape landscape(engine,frame,[](float){pump();if(!open)throw std::runtime_error("Closed during load");});
  Woodland woods(landscape);
  if(window)window->title(player?"Hearth & Levy  |  Motion":fitting?"Hearth & Levy  |  Wardrobe":"Hearth & Levy  |  Battlefield");
  if(o.screen=="clash" || o.screen=="company"){
      const bool duel=o.screen=="clash";
      world.config.fog=false;
      for(int team=0;team<(duel?2:1);++team){
        world.sides[team].automated=false;
        int count=duel?48:10;
        for(int k=0;k<count;++k){
          Point p=duel?Point{(team?1.f:-1.f)*(2.8f+1.423f*(k/12)),(k%12-5.5f)*1.15f}:
                       Point{(k%5-2.f)*1.35f,(k/5-.5f)*1.6f};
          Kind role=duel?Kind::Guard:std::array{Kind::Guard,Kind::Spear,Kind::Champion,Kind::Bowman,Kind::Worker}[k%5];
          int id=world.spawn(role,team,p);
          if(!duel)world.objects[id].angle=world.objects[id].lastAngle=.17f;
        }
      }
      if(!o.aim){o.aim=true;o.at={0,0};}
      if(!o.zoom)o.zoom=duel?5.8f:5.f;
    }
  if(architecture){
    Kind k=Architecture::model(o.model);
    if(o.model=="forum"||o.model=="villa")world.config.slots[0].faction=Faction::Rome;
    if(o.model=="acropolis"||o.model=="cottage")world.config.slots[0].faction=Faction::Greek;
    float radius=spec(k).radius;
    bool row=o.variants&&residence(k);
    for(int i=0;i<(row?3:1);i++){
      Point centre{(row?i-1.f:0.f)*radius*2.47f,0};
      int id=world.spawn(k,k==Kind::Post||k==Kind::Ore||k==Kind::Rock?-1:0,centre);
      auto& display=world.objects[id];
      if(residence(k))display.housePlan=uint8_t(row?i:o.variant);
      if(k==Kind::Farm){
        world.managed=true;
        auto g=crops[o.variant];display.field.planted=g;
        display.field.ready=cropInfo(g).seconds*tickRate;
        world.tick=display.field.ready;display.amount=cropInfo(g).yield;
      }
      if(k==Kind::Pasture){
        for(int n=0;n<4;++n){
          auto& a=world.sheep.emplace_back();
          a.id=n+1;a.pen=id;a.born=n==2?-Community::day/5:-Community::day;
          a.facing=a.previousFacing=n*1.922f+.42f;a.fleece=n==1?0:100;
          a.p=a.prev={n%2?.72f:-.829f,n<2?.949f:-.467f};
        }
      }
      world.spawn(Kind::Worker,0,centre+Point{radius*.61f,radius*.91f+.39f});
    }
    if(row){world.rebuild();if(k==Kind::Manor&&!o.zoom)o.zoom=11.397f;}
    if(!o.zoom)o.zoom=std::max(6.8f,radius*3.15f);
  }
  if(o.screen=="harvest"){
    int tree=world.spawn(Kind::Tree,-1,{-.65f,0});
    auto& node=world.objects[tree];node.amount=8;
    int worker=world.spawn(Kind::Worker,0,{.695f,0});
    auto& u=world.objects[worker];
    u.angle=u.lastAngle=-pi*.5f;
    world.apply(0,{Verb::Target,0,tree,node.p,{worker}});
    if(!o.zoom)o.zoom=4.2f;
  }
  if(!studio&&!player)home(s,o.aim?o.at:Point{},o.zoom,o.heading);
  if(!studio&&!player)for(int t=0;t<int(o.start*tickRate)&&!world.finished();t++)world.step();
  std::printf("Ready in %.2f s\n",seconds(before));
  std::fflush(stdout);
  if(!o.review.empty()){
    if(!studio)throw std::runtime_error("Review requires --screen wardrobe");
    landscape.flush();
    review(engine,scene,frame,s,o.review,o.fallsOnly);
    return 0;
  }
  double accumulated=0;
  std::vector<double> times,gpu,game;
  iso_stats stats=ISO_INIT(iso_stats);
  iso_crowd crowd{};
  auto last=Timer::now();
  double clock=0;
  int warm=interactive?4:52;
  for(int i=-warm;open && (interactive||i<std::max(1,o.bench));i++){
    const auto now=Timer::now();
    double dt=i<0?0:interactive?std::min(.16,seconds(last)):1./60;
    clock+=dt;last=now;
    if(interactive){
      if(studio&&o.smoke&&i>=0){
        // Exercise the window event queue and real panel hit targets.
        auto key=[&](int k){window->send(Signal::KeyDown,k);};
        auto click=[&](float x,float y){
          float scale=std::min(s.w/1460.f,s.h/900.f);
          const Point at{std::floor(x*scale),std::floor(y*scale)};
          window->send(Signal::LeftDown,0,at);
          window->send(Signal::LeftUp,0,at);
        };
        switch(i){
          case 0:key('1');break;
          case 1:click(326,s.h/std::min(s.w/1460.f,s.h/900.f)*.5f-327+64+43*2+21);break;
          case 2:if(studio->current.clothes.head!=people::Headwear::Cap)throw std::runtime_error("Hat control failed");
            key('F');key(Key::Space);key(Key::Left);break;
          case 3:if(studio->row!=1||!studio->moving||studio->heading>=0)throw std::runtime_error("Preview input failed");
            key('6');break;
          case 4:if(studio->current.gear.weapon!=people::Weapon::Bow)throw std::runtime_error("Bow control failed");
            key('M');key('4');break;
          case 5:key('B');key(Key::Tab);break;
          case 6:key('A');key(Key::Tab);break;
        }
      }
      pump();
      for(const auto& event:events){
        if(player)player->input(event);
        else if(studio)studio->input(event);
        else if(event.event==Signal::KeyDown){
          if(event.key==Key::Escape)open=false;
          if(event.key==Key::Space)o.paused=!o.paused;
          if(event.key==Key::Left||event.key==Key::Right)s.cam.heading=(s.cam.heading+(event.key==Key::Left?7:1))&7;
        }else if(event.event==Signal::Wheel)
          s.cam.view_height=std::clamp(s.cam.view_height*(event.key>0?.86f:1.163f),1.f,32.f);
      }
      events.clear();
    }
    if(!studio&&!player&&!o.paused){
      accumulated+=dt;
      while(accumulated>=tickSeconds){world.step();accumulated-=tickSeconds;}
    }
    float alpha=float(accumulated/tickSeconds);
    woods.update(world,alpha);
    if(!fitting && o.pan && i>=0)s.cam.target[0]+=.026;
    s.cam.target[1]=heightAt(float(s.cam.target[0]),float(s.cam.target[2]))+(architecture?1.87:.86);
    if(studio)studio->camera(s);
    frame.camera=s.cam;
    frame.time=float(clock);
    crowd=player?player->sample(scene,s,frame,dt):studio?studio->lineup(scene,o.start+float(clock)):
                   scene.draw(world,0,alpha,s);
    if(architecture){Architecture::draw(scene,world,0,s,alpha);crowd=scene.finish();}
    frame.crowd=&crowd;
    iso_overlay overlay{};
    frame.overlay=nullptr;
    if(player&&player->hud){
      overlay=player->draw(s);frame.overlay=&overlay;
    }else if(studio&&studio->hud){
      overlay=studio->draw(s);frame.overlay=&overlay;
    }
    double logic=seconds(now)*1e3;
    check(iso_render(engine,&frame,nullptr));check(iso_get_stats(engine,&stats));
    if(o.bench && i>=0){
      times.push_back(seconds(now)*1e3);gpu.push_back(stats.gpu_milliseconds);game.push_back(logic);
    }
    if(o.smoke && i>24)break;
  }
  if(o.bench){
    auto measure=[](const char* text,std::vector<double>& list){
      std::ranges::sort(list);
      std::printf("%s median %.3f p95 %.3f max %.3f ms\n",text,list[list.size()/2],list[list.size()*95/100],list.back());
    };
    measure("Frame",times);measure("GPU",gpu);measure("Game",game);
    std::printf("%.2f frames/s\n",1e3*times.size()/std::accumulate(times.begin(),times.end(),0.));
  }
  if(!o.shot.empty())screenshot(engine,s,o.shot);
  std::printf("%dx%d %u figures %u placements %u spp GPU %.2f ms\n",s.w,s.h,crowd.count,crowd.piece_count,scene.samples,stats.gpu_milliseconds);
  std::printf("Cleared %d trees\n",woods.cleared());
  return 0;
}
} // namespace battle::rts
