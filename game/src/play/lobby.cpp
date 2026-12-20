#include "council.hpp"
#include "ui/i18n.hpp"
#include <stdexcept>
#include <cstdlib>

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
std::filesystem::path townSlot(Mode mode){
  static const auto folder=[]()->std::filesystem::path{
    auto root=platform::userDataDir();
    if(root.empty())return {};
    return root/"HearthAndLevy"/"saves";
  }();
  if(folder.empty())return {};
  // Managed campaigns replay the founding seed. Keep incompatible
  // worlds from the earlier map available to their original executable.
  return folder/format("{}.v{}.town",mode==Mode::Host?"hosted":"local",wire::protocol&255);
}
bool savedTown(const std::filesystem::path& file){
  std::error_code error;
  return std::filesystem::is_regular_file(file,error);
}
void nextFaction(Slot& p){p.faction=Faction((int(p.faction)+1)%factionCount(p.seat));}
}

void configureLocalRivals(Settings& settings,int rivals){
  if(rivals<1||rivals>=players)throw std::invalid_argument("Choose 1, 2 or 3 rival towns.");
  for(int i=1;i<players;++i){
    auto& slot=settings.slots[i];
    slot.seat=i<=rivals?Seat::Normal:Seat::Open;
    if(!slot.validFaction())slot.faction=Faction::Medieval;
    slot.ready=slot.bot();
    // In local four-town Muster the two settlements on each flank are allies.
    slot.team=(settings.slots[0].team+(settings.muster&&rivals==3?i%2:i))%players;
  }
}

void Council::matchRules(float y){
  const auto& s=session.settings;
  const bool frontier=s.map==Map::Frontier;
  if(!session.authority()){
    g.label(117,y+10,"MAP");
    g.label(287,y+10,"POPULATION");
    g.label(467,y+10,"FOG OF WAR");
    g.text(117,y+41,i18n::tr(s.muster?"Muster":name(s.map)),gold,Font::Button);
    g.text(287,y+41,i18n::trf("{} people",s.limit),cream,Font::Button);
    g.text(467,y+41,i18n::tr(s.fog?"On":"Off"),cream,Font::Button);
    g.text(117,y+82,i18n::tr(s.muster?"12 days of work. Armies begin in the field.":objective(s.map)),muted,Font::Body);
    return;
  }
  auto publish=[this]{
    for(int i=1;i<players;++i){
      auto& p=session.settings.slots[i];
      if(p.seat==Seat::Human)p.ready=false;
    }
    session.changed();
  };
  g.label(117,y+8,"MAP");
  g.text(582,y+8,i18n::tr(s.muster?"12 days of work. Armies begin in the field."
                          :s.map==Map::Estuary?"Fish the coast. Control the river crossings."
                         :frontier?"Established towns compete for scarce supplies."
                                  :"Choose Frontier for towns or Muster for armies."),
         frontier?gold:muted,Font::Tiny,Aln::Right);
  // Muster uses Frontier's geography and economy. Changing the opening
  // also invalidates readiness so guests can review the terms.
  constexpr float widths[]{62,59,95,76,72,66};
  static_assert(std::size(widths)==int(Map::Count)+1);
  float x=117;
  for(int i=0;i<=int(Map::Count);++i){
    const bool muster=i==int(Map::Count);
    const auto chosenMap=muster?Map::Frontier:Map(i);
    button({x,y+24,widths[i],36},muster?"Muster":name(chosenMap),[this,chosenMap,muster,publish]{
      auto& options=session.settings;
      if(options.map==chosenMap&&options.muster==muster)return;
      if(!limitChosen)options.limit=chosenMap==Map::Frontier?200:120;
      if((muster||chosenMap==Map::Estuary)&&session.mode==Mode::Local)localRivals=players-1;
      options.map=chosenMap;
      options.muster=muster;
      publish();
    },s.map==chosenMap&&s.muster==muster,
       muster?"Start on day 13 with paid troops trained on Frontier. Home returns to town.":objective(chosenMap));
    x+=widths[i]+7;
  }
  g.label(117,y+91,"POPULATION");
  for(int i=0;i<3;++i){
    const int limit=std::array{80,120,200}[i];
    button({241+62.f*i,y+73,56,36},std::to_string(limit),[this,limit,publish]{
      limitChosen=true;
      if(session.settings.limit==limit)return;
      session.settings.limit=limit;
      publish();
    },s.limit==limit,i18n::trf("Allow up to {} people in each town",limit));
  }
  button({435,y+73,147,36},s.fog?"Fog of war on":"Fog of war off",[this,publish]{
    session.settings.fog=!session.settings.fog;
    publish();
  },false,"Hide rival towns and armies outside your sight");
}

void Council::lobby(){
  auto mode=session.mode;
  auto& s=session.settings;
  float y=(g.height-740)*.5f;
  auto own=s.slots[session.local];
  const bool heroAvailable=viewControl.supported();
  auto role=[this]{
    auto p=session.settings.slots[session.local];p.hero=!p.hero;p.ready=false;
    if(session.mode==Mode::Local)session.settings.slots[0].hero=p.hero;
    else session.ready(p);
  };
  auto pickFaction=[this]{
    auto p=session.settings.slots[session.local];nextFaction(p);p.ready=false;
    session.ready(p);
  };
  auto changeName=[this]{
    if(nickname.empty())nickname="Player";
    session.settings.slots[0].name=nickname;
  };
  g.fade({0,0,860,g.height},0x071217,.83f);
  if(i18n::available().size()>1){
    button({g.width-178,20,158,38},i18n::languageName(),[]{i18n::cycle();},false,"Switch interface language");
  }
  panel({78,y,543,740});
  g.crest({140,y+73},83);
  auto headingText=mode==Mode::Local&&localSetup&&own.hero?"One life in the realm":
             mode==Mode::Local?(s.muster?"Lead an army":s.map==Map::Frontier?"Lead a town":"Found a town"):
             mode==Mode::Connecting?"Connecting":"Town lobby";
  g.label(191,y+46,headingText);
  g.text(188,y+88,"Hearth & Levy",cream,Font::Large);
  g.label(581,y+46,"0.1 ALPHA",brass,Aln::Right);
  g.rect({117,y+139,465,1},line);
  if(session.restoring()){
    const int percent=session.restorePercent();
    g.mark(Mark::Castle,{350,y+281},70,gold);
    g.text(350,y+360,i18n::tr(session.mustering()?"Mustering the watch":"Restoring your town"),cream,Font::Large,Aln::Middle);
    g.rect({150,y+419,400,7},line);
    if(percent)g.rect({150,y+419,4.f*percent,7},gold);
    g.text(350,y+461,format("{}%",percent),muted,Font::Bold,Aln::Middle);
    button({190,y+606,320,46},"Cancel",[this]{session.cancelRestore();});
    return;
  }
  if(saveMode!=mode){
    saveMode=mode;
    hasSave=session.authority()&&savedTown(smokeSave.empty()?townSlot(mode):smokeSave);
  }
  if(hasSave&&session.authority()){
    button({451,y+64,131,46},mode==Mode::Host?"Resume LAN":"Resume",[this,mode]{
      if(session.restoreTown(smokeSave.empty()?townSlot(mode):smokeSave))hits.clear();
      else saveMode.reset();
    },false,mode==Mode::Host?"Each player must return to the same seat, faction and team and ready up.":
                            "Continue your last local town with its saved rules.");
  }
  if(mode==Mode::Local){
    auto field=[this](Box b,const std::string& value,Field edit){
      g.rect(b,0x0d181b,.97f);g.border(b,focus==edit?gold:line);
      const bool editing=focus==edit;
      const auto font=g.lengthRaw(value,Font::Bold)>b.w-34?Font::Tiny:Font::Bold;
      std::string text=value;
      if(editing){
        text+="|";
        while(!text.empty()&&g.lengthRaw(text,font)>b.w-28)text.erase(0,1);
      }else{
        if(g.lengthRaw(text,font)>b.w-28){
          float w=b.w-28-g.lengthRaw("...",font);
          while(!text.empty()&&g.lengthRaw(text,font)>w)i18n::popUtf8(text);
          text+="...";
        }
      }
      g.textRaw(b.x+14,b.centre().z,text,cream,font);
      hit(b,[this,edit]{focus=edit;replace=true;},"Click and type to replace");
    };
    g.label(117,y+177,"YOUR NAME");
    g.label(365,y+177,"FACTION");
    field({117,y+197,227,46},nickname,Field::Name);
    button({365,y+197,217,46},format("{}   >",i18n::tr(name(own.faction))),pickFaction);
    auto launch=[this,changeName]{
      changeName();
      configureLocalRivals(session.settings,localRivals);
      session.startFromLobby();
    };
    button({117,y+268,151,42},"Multiplayer",[this]{localSetup=false;focus=Field::None;},!localSetup,
           "Host or join a town on your network");
    button({275,y+268,150,42},"Local game",[this]{localSetup=true;focus=Field::None;session.settings.slots[0].hero=false;},localSetup&&!own.hero,
           "Lead a town against other settlements");
    button({432,y+268,150,42},"Hero mode",[this]{localSetup=true;focus=Field::None;session.settings.slots[0].hero=true;},localSetup&&own.hero,
           heroAvailable?"Play as one resident. Serve your town or leave to lead an outlaw band.":"First person requires hardware ray tracing.",heroAvailable);
    if(!localSetup){
      g.mark(Mark::Castle,{141,y+361},37);
      g.text(181,y+351,i18n::tr("Host a match"),cream,Font::Button);
      g.text(181,y+376,i18n::tr("Choose the map, teams and up to four towns."),muted);
      button({117,y+400,465,48},"Host on LAN",[this,changeName]{
        changeName();
        auto previous=session.settings;
        for(int i=1;i<players;++i){
          auto& guest=session.settings.slots[i];
          guest.seat=Seat::Open;
          if(!guest.validFaction())guest.faction=Faction::Medieval;
          guest.ready=false;
        }
        if(session.host()){
          addresses=session.joinAddresses();session.changed();
        }else session.settings=std::move(previous);
      },true);
      g.rect({117,y+481,465,1},line,.65f);
      g.mark(Mark::Flag,{141,y+526},34);
      g.text(181,y+514,i18n::tr("Join by address"),cream,Font::Button);
      g.text(181,y+539,i18n::tr("Enter the host's IPv4 address and port."),muted);
      field({117,y+563,292,46},address,Field::Address);
      button({421,y+563,161,46},"Join town",[this,changeName]{
        changeName();session.join(address,nickname,session.settings.slots[0].faction);
      },false,"Get the address from the host's town lobby",!address.empty());
      button({117,y+636,319,50},format("{}    /    {}",i18n::tr(own.hero?"Play hero":"Quick game"),i18n::tr(s.muster?"Muster":name(s.map))),
             launch,false,"Play locally with the current settings");
    }else{
      auto &rival=s.slots[1];
      g.label(117,y+353,"FIRST RIVAL");
      button({241,y+333,165,38},format("{}   >",i18n::tr(name(rival.faction))),[this]{
        auto& ai=session.settings.slots[1];ai.seat=Seat::Normal;ai.ready=true;nextFaction(ai);
      },false,"Cycle the first AI rival's culture. Barbarian is an AI faction.");
      g.text(117,y+392,i18n::tr(own.hero?"Work for your town or leave to lead a band.":
        rival.raiders()?"Barbarian raiders favour timber and an early watch.":
        s.muster?"Begin with troops trained and ready for orders.":
        s.map==Map::Frontier?"Start with 64 adults, workshops and a timber shortage.":
        "Found a town with eight people in four households."),cream);
      g.text(117,y+422,i18n::tr(own.hero?"Enter the world on foot. Press B to see your choices.":
             s.muster&&localRivals==3?"Two teams of two towns face each other across the map.":objective(s.map)),
             muted,Font::Tiny);
      g.rect({117,y+449,465,1},line,.65f);
      matchRules(y+465);
      g.label(117,y+605,s.muster?"AI TOWNS":"AI RIVALS");
      for(int n=1;n<players;++n){
        button({241+62.f*(n-1),y+587,56,36},std::array{"One","Two","Three"}[n-1],
           [this,n]{localRivals=n;},localRivals==n,
           s.muster&&n==3?std::string(i18n::tr("Lead one town alongside an ally against two rivals.")):
                              i18n::trf("Lead one of {} independent towns in local play",n+1));
      }
      g.text(582,y+605,i18n::tr(s.muster&&localRivals==3?"Two vs two":"Independent towns"),muted,Font::Tiny,Aln::Right);
      button({117,y+636,319,50},i18n::trf("{}   /   {} towns",i18n::tr(own.hero?"Start as hero":s.muster?"Muster armies":"Start local game"),
              localRivals+1),launch,true);
    }
    button({451,y+636,131,50},"Quit",[]{open=false;});
    g.text(117,y+710,i18n::tr(localSetup?"Your town runs locally. Pause or change speed as host.":
        "On LAN, everyone uses the same game version."),dim,Font::Tiny);
    return;
  }
  if(mode==Mode::Connecting){
    g.text(117,y+220,i18n::tr("Waiting for the host..."),cream,Font::Button);
    button({117,y+610,465,45},"Cancel",[this]{session.leave();});
    return;
  }
  bool host=session.authority();
  const bool localOnly=addresses.size()==1&&addresses.front()=="127.0.0.1";
  g.label(117,y+170,!host?"CONNECTED TO HOST":localOnly?"THIS COMPUTER ONLY":"SHARE AN ADDRESS");
  if(host){
    if(addresses.empty())g.text(117,y+205,i18n::trf("Local port {}",session.port()),cream,Font::Button);
    for(int n=0;n<std::min(2,int(addresses.size()));n++)
      g.text(117,y+199+27*n,format("{}:{}",addresses[n],session.port()),cream,Font::Button);
  }else g.text(117,y+208,i18n::tr("Choose your role, then ready up."),cream,Font::Button);
  button({422,y+180,160,45},own.hero?"Hero mode   >":"Town leader   >",role,own.hero,
         heroAvailable?"Choose who you play. Each seat picks its own role.":"Hero mode requires hardware ray tracing.",
         heroAvailable||own.hero);
  g.label(117,y+271,"PLAYER");
  g.label(278,y+271,"FACTION");
  g.label(429,y+271,"TEAM");
  g.label(509,y+271,"READY");
  for(int i=0;i<players;i++){
    auto& p=s.slots[i];float row=y+295+53*i;
    if(p.seat==Seat::Human){
      const auto title=p.hero?fit(p.name,81)+"   Hero":fit(p.name,141);
      g.text(117,row+18,title,session.local==i?gold:cream,Font::Bold);
      if(title!=p.name)hit({117,row,142,38},{},p.name);
    }else{
      button({117,row,142,38},name(p.seat),[this,i]{
        auto& p=session.settings.slots[i];
        p.seat=p.seat==Seat::Open?Seat::Easy:p.seat==Seat::Closed?Seat::Open:Seat(int(p.seat)+1);
        if(!p.validFaction())p.faction=Faction::Medieval;
        p.ready=p.bot();session.changed();
      },false,"Cycle open, AI difficulty and closed seats",host);
    }
    if(!p.active())continue;
    button({271,row,129,38},name(p.faction),[this,i,pickFaction]{
      if(i==session.local)pickFaction();
      else{nextFaction(session.settings.slots[i]);session.changed();}
    },false,p.raiders()?"Barbarian raiders prioritise timber and training.":"Choose a faction",session.local==i||(host&&p.bot()));
    button({422,row,63,38},std::to_string(p.team+1),[this,i]{
      auto& entry=session.settings.slots[i];entry.team=(entry.team+1)%players;
      if(i&&entry.seat==Seat::Human)entry.ready=false;
      session.changed();
    },false,"The host chooses teams",host);
    g.mark(p.ready||p.bot()?Mark::Check:Mark::Diamond,{538,row+18},22,p.ready||p.bot()?green:dim);
  }
  g.rect({117,y+515,465,1},line);
  matchRules(y+527);
  button({117,y+649,139,48},"Leave",[this]{limitChosen=false;session.leave();});
  button({271,y+649,311,48},host?"Begin match":own.ready?"Ready   /   Undo":"Ready up",[this,host]{
    if(host)session.startFromLobby();
    else{auto p=session.settings.slots[session.local];p.ready=!p.ready;session.ready(p);}
  },true);
}
void Council::help(){
  struct Help {const char* input;const char* action;};
  struct Section {const char* name;const char* title;std::span<const Help> rows;};
  static constexpr Help view[]{
    {"W A S D or middle drag","Move the camera"},{"Scroll","Zoom at the pointer"},
    {"Q / E","Rotate the view"},{"Home","Find the town centre"},
    {"Click the map","Go to a place"},{"Scroll over the map","Change map scale"},
    {"Space","Pause or resume"},{"- / + / 0","Slower / faster / 1x"},
    {"Tab","Show or hide the HUD"},{"Escape","Back or match menu"}};
  static constexpr Help townKeys[]{
    {"1 / 2 / 3","Town / People / Work"},{"4 / 5 / 6","Trade / Build / Accounts"},
    {"7 or I","Inventory"},{"8 / L","Clothing / Life skills"},
    {"U / T","Homes / Trade office"},{"Right-click an item","Allocate or trade"},
    {"J","Volunteer for an errand"},{"V","Take over a resident"},
    {"Click a building","Inspect the site"},{"9","Show controls"}};
  static constexpr Help orders[]{
    {"Click / Shift + click","Select / Change group"},{"B / Ctrl + A","Orders / Everyone"},
    {"M / R","Militia / Stand down"},{"X / Ctrl + R","Stop / Recall"},
    {"Right-click","Move, work or attack"},{"Ctrl + right-click","Advance and engage"},
    {"P then click / H","Patrol / Hold"},{"G / Shift + G","Watch / War council"},
    {"Ctrl / Alt + 1 to 4","Save / Recall group"},{"F1 through F4","Roster formation"}};
  static constexpr Help eyes[]{
    {"W A S D / Shift","Walk / Sprint"},{"Hold E at a site","Work for the town"},
    {"Hold F by a resource","Gather for yourself"},{"R at a door","Browse the counter"},
    {"Scroll / arrows","Change item"},{"E / F / Q","Choose a listed action"},
    {"Left mouse","Strike, throw or draw"},{"Hold left, release","Power attack or shoot"},
    {"Right mouse","Guard or cancel draw"},{"V","Return to town"}};
  static constexpr Section subjects[]{
    {"View","CAMERA & TIME",view},{"Town","PEOPLE & STORES",townKeys},
    {"Orders","SELECT & COMMAND",orders},{"First person","WORK & FIGHT",eyes}};
  heading("Controls",Mark::Eye,574);
  float x=42;
  for(int i=0;i<4;++i){
    float width=i==3?109.f:i==2?84.f:73.f;
    button({x,179,width,31},subjects[i].name,[this,i]{helpCategory=i;},helpCategory==i);
    x+=width+3;
  }
  auto& section=subjects[helpCategory];
  g.label(42,237,section.title);
  int i=0;
  for(auto row:section.rows){
    if(i%2==0)g.rect({38,250+i*32.f,357,32},blue,.33f);
    label(266+i++*32.f,row.input,row.action);
  }
  divider(581);
  constexpr std::string_view hints[]{
    "Only the host can change the shared clock.",
    "Your bag, home and town hold separate goods.",
    "Drag to select a group. F follows one resident.",
    "Stand still and face the work to see the prompt."};
  g.text(42,605,i18n::tr(hints[helpCategory]),muted,Font::Tiny);
  button({42,625,349,30},"Back to town",[this]{setPage(Page::None);});
}
void Council::menu(){
  const bool canSave=session.authority()&&!world().finished();
  const bool hasLangs=i18n::available().size()>1;
  heading("Match",Mark::Cog,(canSave?405.f:356.f)+(hasLangs?49.f:0.f));
  label(197,"Connection",session.online()?session.authority()?"Hosting":"Guest":"Local");
  button({42,228,349,38},"Back to town",[this]{setPage(Page::None);},true);
  button({42,277,349,38},"Controls",[this]{setPage(Page::Help);});
  if(canSave){
    const bool lan=session.mode==Mode::Host;
    button({42,326,349,38},confirmSave?"Replace previous save?":lan?"Save LAN town":"Save town",[this]{
      const auto mode=session.mode;
      const auto file=smokeSave.empty()?townSlot(mode):smokeSave;
      if(file.empty()){session.message("No local save folder is available.");return;}
      if(!confirmSave&&savedTown(file)){confirmSave=true;return;}
      confirmSave=false;
      session.save(file);
      saveMode.reset();
    },confirmSave,confirmSave?"Click again to replace the save, or press Escape to cancel.":
        lan?"Save all towns. Rejoin the host in the same seats to continue.":"Resume from the main menu.");
  }
  const float exitY=canSave?424.f:375.f;
  button({42,exitY-49,349,38},session.mode==Mode::Local?"Return to lobby":session.authority()?"Return everyone to lobby":"Leave match",[this]{
    if(session.authority())session.lobby();else session.leave();page=Page::None;
  });
  button({42,exitY,349,38},"Exit game",[]{open=false;});
  if(hasLangs){
    button({42,exitY+49,349,38},i18n::trf("Language: {}",i18n::languageName()),[]{i18n::cycle();},
           false,"Switch interface language");
  }
}
} // namespace battle::rts
