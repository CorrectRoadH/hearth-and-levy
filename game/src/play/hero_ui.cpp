#include "council.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
std::string_view callName(HeroOrder order){
  switch(order){
    case HeroOrder::Hold:return "Hold ground";
    case HeroOrder::Advance:return "Advance";
    case HeroOrder::Return:return "Defend camp";
    case HeroOrder::Hunt:return "Free raid";
    default:return "Follow";
  }
}
}

bool Council::heroInput(const Input& e){
  const auto& h=town().hero;
  if(e.event==InputEvent::FocusLost)leavingTown=journalOpen=false;
  if(!viewControl.active()||e.event!=InputEvent::KeyDown)return false;
  if(e.value==KeyEscape&&journalOpen){
    journalOpen=leavingTown=false;
    return true;
  }
  if(e.value=='B'){
    journalOpen=!journalOpen;
    leavingTown=false;
    return true;
  }
  if(e.value=='V')journalOpen=leavingTown=false;
  if(session.paused||!h.resident)return false;
  auto send=[&](HeroOrder choice){
    command({Verb::Hero,int(choice),h.resident});
  };
  if(journalOpen&&!leavingTown){
    if(e.value=='G'){send(HeroOrder::Weapon);return true;}
    if(e.value=='K'){send(HeroOrder::Club);return true;}
    if(e.value=='P'){send(HeroOrder::Pouch);return true;}
  }
  if(!h.outlaw){
    if(journalOpen&&e.value=='L'){leavingTown=true;return true;}
    if(leavingTown&&e.value==KeyReturn){
      leavingTown=journalOpen=false;
      send(HeroOrder::Leave);
      return true;
    }
    return false;
  }
  if(e.value=='C')send(HeroOrder::Camp);
  else if(e.value=='R')send(HeroOrder::Recruit);
  else if(e.value>='1'&&e.value<='5')send(HeroOrder(int(HeroOrder::Follow)+int(e.value-'1')));
  else if(e.value!='J')return false;
  return true;
}

void Council::heroHud(){
  const auto& h=town().hero;
  const auto* hero=town().find(h.resident);
  if(!hero||!viewControl.active()||world().objects[h.resident].inside)return;
  const auto& satchel=hero->possessions;
  if(!journalOpen){
    g.fade({0,11,298,52},0x071013,.65f,false,false);
    g.mark(h.outlaw?Mark::Swords:Mark::Person,{33,37},23,gold);
    g.text(54,36,h.outlaw?format("{}   /   {}   /   B",i18n::tr(callName(h.order)),h.followers):std::string(i18n::tr("Hero    /    B   Journal")),
           cream,Font::Bold);
    return;
  }
  const float x=26,y=84;
  g.panel({x,y,334,leavingTown?252.f:h.outlaw?450.f:354.f},false,.95f);
  g.label(x+18,y+25,h.outlaw?"OUTLAW BAND":"HERO");
  g.text(x+316,y+25,"B   Close",muted,Font::Tiny,Aln::Right);
  g.text(x+18,y+58,residentName(h.resident),cream,Font::Heading);
  g.text(x+316,y+58,h.outlaw?i18n::trf("{} followers",h.followers):i18n::trf("{} coins",hero->pocket),
         gold,Font::Bold,Aln::Right);
  g.rect({x+18,y+81,298,1},line);
  auto row=[&](float dy,std::string_view code,std::string_view text,Colour c=cream){
    g.text(x+18,y+dy,code,gold,Font::Bold);
    g.text(x+85,y+dy,text,c,Font::Body);
  };
  if(!leavingTown){
    const float top=h.outlaw?341.f:245.f;
    g.rect({x+18,y+top,298,1},line);
    row(top+24,"G","Cycle personal weapons");
    row(top+52,"K",i18n::trf("Shape club    /    {} timber",satchel[Resource::Wood]));
    row(top+80,"P",i18n::trf("Fill pouch    /    {} stone",satchel[Resource::Stone]));
  }
  if(!h.outlaw){
    if(leavingTown){
      g.text(x+18,y+110,"Leave for good?",gold,Font::Button);
      g.text(x+18,y+139,"Your personal gear goes with you.",cream,Font::Body);
      g.text(x+18,y+164,"Your town will treat you as an enemy.",red,Font::Body);
      row(204,"Enter","Leave and lead a band");
      row(230,"Esc","Stay in town",muted);
    }else{
      row(108,"E / F","Work for town or yourself");
      row(137,"R","Inspect a building");
      row(166,"J","Volunteer for an errand");
      row(195,"V","Survey your surroundings");
      row(224,"L","Leave town and turn outlaw",red);
    }
    return;
  }
  const bool built=world().valid(h.camp)&&world().objects[h.camp].complete();
  row(106,"Bag",i18n::trf("{} timber    {} food",satchel[Resource::Wood],satchel[Resource::Food]));
  if(built){
    row(134,"Camp",i18n::trf("{} food    {} timber    {} gold",h.food,h.wood,h.gold));
    row(162,"R","Recruit at camp for 2 food");
    row(190,"E","Store loot or eat at camp");
  }else{
    row(134,"E","Gather timber, stone or berries");
    row(162,h.camp?"E":"C",h.camp?"Build the camp":"Pitch camp for 4 timber");
    row(190,"","Find a clearing beyond town",muted);
  }
  g.rect({x+18,y+212,298,1},line);
  row(233,"1 / 2","Follow me / Hold here");
  row(261,"3 / 4","Advance / Defend camp");
  row(289,"5","Raid on your own");
  row(317,"E","Loot a rival store");
}

void Council::heroMap(){
  const auto& h=town().hero;
  const bool alive=world().valid(h.resident);
  if(page==Page::Menu){menu();return;}
  if(page==Page::Help){help();return;}
  const float mid=g.width*.5f;
  const float at=g.height-119;
  panel({mid-256,at,512,96});
  const int team=h.outlaw?bandVictory(session.local):world().config.slots[session.local].team;
  const auto label=world().finished()?std::string(i18n::tr(world().winner==players?"Draw":world().winner==team?
      (h.outlaw?"Your band prevailed":"Your town prevailed"):"Defeat")):
      !alive?std::string(i18n::tr("Your journey has ended")):h.outlaw?
      i18n::trf("{}    /    {} followers",residentName(h.resident),h.followers):residentName(h.resident);
  g.text(mid,at+23,label,cream,Font::Button,Aln::Middle);
  button({mid-232,at+44,278,36},session.paused&&session.authority()?"Resume    Space":"Return to hero    V",[this]{
    if(session.paused&&session.authority())session.pause(false);
    else viewControl.request(town().hero.resident);
  },true,"",alive&&!world().finished());
  button({mid+56,at+44,176,36},"Menu    Esc",[this]{setPage(Page::Menu);});
  if(alive){
    const auto& u=world().objects[h.resident];
    Point marker=project(u.prev+(u.p-u.prev)*session.alpha,2.35f);
    g.mark(Mark::Down,marker,22,gold);
  }
  if(session.notice>0)g.text(mid,at-25,session.status,gold,Font::Bold,Aln::Middle);
  else if(session.paused)g.text(mid,at-25,"Paused by host",cream,Font::Bold,Aln::Middle);
}
} // namespace battle::rts
