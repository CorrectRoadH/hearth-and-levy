#include "council.hpp"
#include "ui/i18n.hpp"
namespace battle::rts {
using namespace ink;
using std::format;

// Only display proposals and journeys known to this seat. A report on a
// foreign settlement is a dated observation and never an object handle.
void Council::relations(){
  const auto& t=town();
  const auto& w=world();
  heading("Neighbours",Mark::Flag,684);
  std::vector<int> others;
  for(int i=0;i<players;++i)
    if(i!=session.local&&w.config.slots[i].active()&&w.sides[i].defeated<0)others.push_back(i);
  if(others.empty()){g.text(42,196,"No other towns remain.",muted);return;}
  if(std::ranges::find(others,borderSeat)==others.end())borderSeat=others.front();
  auto townName=[&](int i){
    const auto& seat=w.config.slots[i];
    return seat.name.empty()?format("{} {}",i18n::tr(name(seat.faction)),i+1):seat.name;
  };
  float stride=354.f/float(others.size());
  for(int i=0;i<int(others.size());++i){
    const int seat=others[i];
    button({42+i*stride,182,stride-5,38},fit(townName(seat),stride-17),
           [this,seat]{borderSeat=seat;},seat==borderSeat);
  }
  const int seat=borderSeat;
  const auto& link=t.borders[seat];
  const bool signedPact=link.signedPact();
  const bool atWar=t.war.incoming[seat].tick||(t.war.rival==seat&&t.war.declared());
  auto change=[this,seat](Relations kind,int value){
    Command c{Verb::Relations,int(kind),seat};
    c.rate=value;
    command(std::move(c));
  };
  label(254,"Relations",atWar?"At war":signedPact?"Free trade":link.invited?"Offer received":
        link.proposed?"Waiting for reply":w.allied(session.local,seat)?"Allied":"Independent",
        atWar?red:signedPact?green:gold);
  button({42,279,349,38},signedPact?"End trade agreement":link.proposed?"Withdraw proposal":
      link.invited?"Accept free trade":"Propose free trade",[change,active=link.proposed]{
        change(Relations::FreeTrade,!active);
      },!link.proposed,"Both parties must agree. Free trade also stops fighting between the two towns.",!atWar);
  g.text(42,339,"A signed pact protects both sides from attacks.",muted,Font::Tiny);
  divider(362);
  g.label(42,385,"TRAVEL RIGHTS");
  for(int i=0;i<3;++i)
    button({42+118.f*i,405,112,37},std::array{"Stay home","Visits","Settlement"}[i],
        [change,i]{change(Relations::Travel,i);},i==int(link.policy),
        std::array{"Close civilian travel in both directions","Allow visits to markets in both towns",
          "Allow permanent moves when both towns agree and the host has a free home"}[i],signedPact);
  g.text(42,464,!signedPact?"Sign a pact to allow civilian travel.":link.policy==Travel::Stay?
      "No visitors. Caravans can still trade.":link.policy==Travel::Visit?
      "Visitors shop, meet neighbours and return home.":"Both towns must allow a permanent move.",muted,Font::Tiny);
  label(500,"Market visits",i18n::trf("{} trips   /   {} purchases",link.visits,link.purchases));
  label(529,"New neighbours",i18n::trf("{} arrived   /   {} left",link.arrivals,link.moved));
  divider(551);
  const auto& report=t.survey;
  g.label(42,575,"LAST SCOUT REPORT");
  if(report.returned){
    const auto place=report.site!=Kind::Count?objectName(report.site):std::string(i18n::tr("Road"));
    const int since=(w.tick-report.observed)/tickRate;
    g.text(42,605,fit(i18n::trf("{}   /   {} hostile   /   {} s ago",place,report.hostiles,since),348),cream,Font::Bold);
    button({42,629,349,36},report.turnedBack?"Locate last contact":"View reported position",[this,p=report.point]{centre(p);},
           false,"See where the scout observed this. Current visibility still applies.");
  }else{
    g.text(42,608,"No scouts have brought word home.",muted,Font::Body);
    g.text(42,634,"A returning scout reports roads and patrols.",muted,Font::Tiny);
  }
  button({42,699,170,40},"War council",[this]{setPage(Page::War);});
  button({221,699,170,40},"Field orders",[this]{setPage(Page::Orders);});
}

void Council::justice(){
  heading("Town court",Mark::Laurel,662);
  const auto& t=town();
  std::vector<int> cases;
  for(const auto& r:t.adults)if(r.debt||r.offences)cases.push_back(r.id);
  label(195,"Open cases",std::to_string(cases.size()),cases.empty()?green:gold);
  if(cases.empty()){
    g.mark(Mark::Laurel,{216,285},71,brass);
    g.text(216,353,"No outstanding complaints",cream,Font::Button,Aln::Middle);
    g.text(216,386,"Debts, theft and repeated refusals come here.",muted,Font::Tiny,Aln::Middle);
    button({42,445,349,41},"Review town rules",[this]{setPage(Page::Leader);});
    return;
  }
  auto pos=std::ranges::find(cases,caseId);
  if(pos==cases.end()){
    pos=cases.begin();
    caseId=*pos;
    confirmExile=0;
  }
  const auto cursor=int(pos-cases.begin()),count=int(cases.size()),id=*pos;
  const auto& r=*t.find(id);
  const auto& f=t.families[r.family];
  stepper({42,222,349,38},i18n::trf("{}   /   Household {}",residentName(id),f.id),
     [this,prev=cases[(cursor+count-1)%count]]{caseId=prev;confirmExile=0;},
     [this,next=cases[(cursor+1)%count]]{caseId=next;confirmExile=0;});
  label(295,"Offences",std::to_string(r.offences));
  label(326,"Debt",i18n::trf("{} coins",r.debt),r.debt?red:cream);
  label(357,"Payment due",!r.debt?std::string(i18n::tr("Settled")):world().tick>=r.deadline?std::string(i18n::tr("Overdue")):
        i18n::trf("In {} s",1+(r.deadline-world().tick)/tickRate),r.debt&&world().tick>=r.deadline?red:cream);
  label(388,"Savings",i18n::trf("{} personal   /   {} family",r.pocket,f.coins));
  label(419,"Family trust",format("{} / 100",f.civic.trust));
  divider(441);
  auto rule=[this,id](Justice action){
    command({Verb::Justice,int(action),0,{}, {id}});
    confirmExile=0;
  };
  button({42,462,170,40},"Pardon",[rule]{rule(Justice::Pardon);},true,"Forgive this debt and clear offences");
  button({221,462,170,40},"Collect debt",[rule]{rule(Justice::Restitution);},false,
    "Draw from personal savings and then spare household money. Protect meals.",r.debt>0);
  g.text(42,526,"Exiles can join a band and raid any town.",red,Font::Body);
  bool can=t.canExile(r,world().tick)&&!world().objects[r.id].afloat;
  if(confirmExile==id&&can){
    button({42,555,170,40},"Confirm exile",[rule]{rule(Justice::Exile);},false,"Expel this person permanently");
    button({221,555,170,40},"Cancel",[this]{confirmExile=0;},true);
  }else button({42,555,349,40},"Exile from town",[this,id]{confirmExile=id;},false,
      r.equipped.borrowed?"Return the town's loans before sending someone into exile.":
      r.trip.active()||r.post.duty==Duty::Expedition||world().objects[r.id].afloat?"Recall the resident and wait for their return.":
      "Reserved for repeat offences or overdue debt. Sole carers and current leaders cannot be exiled.",can);
  if(!can)g.text(42,621,"Protected resident or no grounds for exile.",muted,Font::Tiny);
  button({42,680,170,38},"Household",[this,key=f.id]{openFamily(key,true);});
  button({221,680,170,38},"Town rules",[this]{setPage(Page::Leader);});
}
} // namespace battle::rts
