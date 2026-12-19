#include "council.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
void nextFaction(Slot& p){p.faction=Faction((int(p.faction)+1)%int(Faction::Count));}
}
void Council::lobby(){
  auto mode=session.mode;
  auto& s=session.settings;
  float y=(g.height-740)*.5f;
  auto own=s.slots[session.local];
  auto pickFaction=[this]{
    auto p=session.settings.slots[session.local];nextFaction(p);p.ready=false;
    session.ready(p);
  };
  auto changeName=[this]{
    if(nickname.empty())nickname="Player";
    session.settings.slots[0].name=nickname;
  };
  g.fade({0,0,860,g.height},0x071217,.83f);
  panel({78,y,543,740});
  g.mark(own.faction==Faction::Medieval?Mark::Castle:own.faction==Faction::Rome?Mark::Eagle:Mark::Helmet,{140,y+75},60,gold);
  g.label(191,y+46,"ISO-BATTLE");
  g.text(188,y+89,mode==Mode::Local?"Found a town":mode==Mode::Connecting?"Connecting":"Town lobby",cream,Font::Large);
  g.rect({117,y+139,465,1},line);
  if(mode==Mode::Local){
    auto field=[this](Box b,const std::string& value,Field edit){
      g.rect(b,0x0d181b,.97f);g.border(b,focus==edit?gold:line);
      g.text(b.x+14,b.centre().z,value+(focus==edit?"|":""),cream,Font::Bold);
      hit(b,[this,edit]{focus=edit;replace=true;},"Click and type to replace");
    };
    g.label(117,y+177,"YOUR NAME");
    g.label(365,y+177,"FACTION");
    field({117,y+197,227,46},nickname,Field::Name);
    button({365,y+197,217,46},format("{}   >",name(own.faction)),pickFaction);
    g.text(117,y+290,"Play together",cream,Font::Heading);
    g.text(117,y+324,"Host a shared world for up to four towns.",muted);
    button({117,y+357,465,50},"Host on LAN",[this,changeName]{
      changeName();
      if(session.host()){
        session.settings.slots[1].seat=Seat::Open;addresses=localAddresses();session.changed();
      }
    },true);
    g.label(117,y+453,"HOST ADDRESS");
    field({117,y+473,292,46},address,Field::Address);
    button({421,y+473,161,46},"Join town",[this,changeName]{
      changeName();session.join(address,nickname,session.settings.slots[0].faction);
    });
    g.text(117,y+545,"Enter the host's IPv4 address and port.",muted,Font::Body);
    g.rect({117,y+586,465,1},line);
    button({117,y+621,319,50},"Start a local town",[this,changeName]{
      changeName();
      session.settings.slots[1].seat=Seat::Normal;
      session.settings.slots[1].team=(session.settings.slots[0].team+1)%players;
      session.start();
    });
    button({451,y+621,131,50},"Quit",[]{open=false;});
    g.text(117,y+703,"Local play uses the same host rules against an AI town.",dim,Font::Tiny);
    return;
  }
  if(mode==Mode::Connecting){
    g.text(117,y+220,"Waiting for the host...",cream,Font::Button);
    button({117,y+610,465,45},"Cancel",[this]{session.leave();});
    return;
  }
  bool host=session.authority();
  g.label(117,y+170,host?"SHARE AN ADDRESS":"CONNECTED TO HOST");
  if(host){
    if(addresses.empty())g.text(117,y+205,format("Local port {}",session.port()),cream,Font::Button);
    for(int n=0;n<std::min(2,int(addresses.size()));n++)
      g.text(117,y+199+27*n,format("{}:{}",addresses[n],session.port()),cream,Font::Button);
  }else g.text(117,y+208,"Choose your faction, then ready up.",cream,Font::Button);
  g.label(117,y+271,"PLAYER");
  g.label(278,y+271,"FACTION");
  g.label(429,y+271,"TEAM");
  g.label(509,y+271,"READY");
  for(int i=0;i<players;i++){
    auto& p=s.slots[i];float row=y+295+53*i;
    if(p.seat==Seat::Human){
      auto title=p.name;
      if(title.size()>14)title=title.substr(0,13)+"...";
      g.text(117,row+18,title,session.local==i?gold:cream,Font::Bold);
    }else{
      button({117,row,142,38},name(p.seat),[this,i]{
        auto& p=session.settings.slots[i];
        p.seat=p.seat==Seat::Open?Seat::Easy:p.seat==Seat::Closed?Seat::Open:Seat(int(p.seat)+1);
        p.ready=p.bot();session.changed();
      },false,"Cycle open, AI difficulty and closed seats",host);
    }
    if(!p.active())continue;
    button({271,row,129,38},name(p.faction),[this,i,pickFaction]{
      if(i==session.local)pickFaction();
      else{nextFaction(session.settings.slots[i]);session.changed();}
    },false,"Choose a faction",session.local==i||(host&&p.bot()));
    button({422,row,63,38},std::to_string(p.team+1),[this,i]{
      auto& entry=session.settings.slots[i];entry.team=(entry.team+1)%players;
      if(i&&entry.seat==Seat::Human)entry.ready=false;
      session.changed();
    },false,"The host chooses teams",host);
    g.mark(p.ready||p.bot()?Mark::Check:Mark::Diamond,{538,row+18},22,p.ready||p.bot()?green:dim);
  }
  g.rect({117,y+515,465,1},line);
  g.label(117,y+542,"MAP");
  button({117,y+562,231,42},name(s.map),[this]{
    auto& m=session.settings.map;m=Map((int(m)+1)%int(Map::Count));session.changed();
  },false,"Choose map",host);
  button({360,y+562,222,42},s.fog?"Fog of war on":"Fog of war off",[this]{
    session.settings.fog=!session.settings.fog;session.changed();
  },false,"Enable or disable fog of war",host);
  button({117,y+649,139,48},"Leave",[this]{session.leave();});
  button({271,y+649,311,48},host?"Begin match":own.ready?"Ready   /   Undo":"Ready up",[this,host]{
    if(host)session.start();
    else{auto p=session.settings.slots[session.local];p.ready=!p.ready;session.ready(p);}
  },true);
}
void Council::help(){
  heading("Controls",Mark::Eye,693);
  struct Help {const char* key;const char* action;};
  int n=0;
  for(auto item:std::initializer_list<Help>{{"Click or drag","Select residents"},{"Shift + click","Change selection"},
          {"Right click land","Move selection"},{"Right click resource","Public contract"},
          {"Right click building","Build, repair or shelter"},{"Right click enemy","Attack"},
          {"Ctrl + right click","Advance and engage"},{"X   /   R","Recall   /   Release"},
          {"H   /   F","Hold   /   Follow"},{"Mouse wheel","Zoom"},{"WASD or middle drag","Pan"},
          {"Q   /   E","Turn camera"},{"Home","Town centre"},{"Space","Pause as host"},
          {"1 through 9","Open council panels"},{"I   /   L","Inventory   /   Life Skills"},
          {"G   /   U","Watch   /   Households"},{"P   /   drag wall","Patrol   /   Fortify"},
          {"Right click item","Allocate or trade"},{"Click home or field","Chest or planting"},{"Tab","Hide interface"},{"Escape","Close panel or menu"}}){
    label(191+27.f*n++,item.key,item.action);
  }
}
void Council::menu(){
  heading("Match",Mark::Cog,356);
  label(197,"Connection",session.online()?session.authority()?"Hosting":"Guest":"Local");
  button({42,228,349,38},"Back to town",[this]{setPage(Page::None);},true);
  button({42,277,349,38},"Controls",[this]{setPage(Page::Help);});
  button({42,326,349,38},session.authority()?"Return everyone to lobby":"Leave match",[this]{
    if(session.authority())session.lobby();else session.leave();page=Page::Town;
  });
  button({42,375,349,38},"Exit game",[]{open=false;});
}
} // namespace battle::rts
