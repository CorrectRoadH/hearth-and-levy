#include "council.hpp"
#include "rts/hydrology.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
void Council::docks(){
  auto& w=world();
  const bool tidal=w.config.map==Map::Estuary;
  heading("Fishing wharf",Mark::Flag,tidal?676.f:327.f);
  if(!tidal){
    g.text(42,206,"This map has no navigable water.",cream,Font::Bold);
    g.text(42,237,"Choose Estuary in the lobby for rivers and sea.",muted,Font::Tiny);
    button({42,284,349,42},"Manage farms",[this]{setPage(Page::Fields);});
    return;
  }
  std::vector<int> ports;
  for(int id:w.structures){
    const auto& wharf=w.objects[id];
    if(wharf.owner==session.local&&wharf.kind==Kind::Wharf&&wharf.alive())ports.push_back(id);
  }
  if(ports.empty()){
    auto pending=std::ranges::find(town().plans,Kind::Wharf,&Proposal::kind);
    if(pending!=town().plans.end()){
      const auto marked=pending->site;
      const bool seen=w.sight[session.local].at(marked)==2;
      auto surveyor=std::ranges::find_if(town().adults,[](const Resident& r){
        return r.job==Job::Explore&&r.agreement.publicWork();
      });
      const bool first=pending==town().plans.begin();
      g.portrait(int(Resource::Fish),{74,220},70);
      g.text(122,208,"Wharf planned",cream,Font::Button);
      const auto detail=!first?"Other plans come first.":seen?"Waiting for a building crew.":
        surveyor!=town().adults.end()?"A surveyor is on the way.":"Waiting for a surveyor.";
      g.text(122,233,detail,muted,Font::Body);
      const auto& bill=spec(Kind::Wharf).cost;
      label(303,"Wood",format("{} / {}",side().stock[1],bill[1]));
      label(335,"Stone",format("{} / {}",side().stock[2],bill[2]));
      button({42,371,349,40},"Find planned wharf",[this,marked]{follow=false;centre(marked);},true);
      button({42,420,349,40},"Review building plans",[this]{setPage(Page::Projects);});
      divider(489);
      g.label(42,520,"NEXT STEPS");
      g.text(42,551,"Surveyors need daylight and a paid shift.",muted,Font::Body);
      g.text(42,583,"Keep a scout nearby to start sooner.",muted,Font::Body);
      button({42,635,349,41},"Choose a scout",[this]{setPage(Page::Orders);});
      return;
    }
    const auto bank=wharfSite(w,session.local,side().capital,55.f);
    const auto cost=spec(Kind::Wharf).cost;
    g.portrait(int(Resource::Fish),{74,220},70);
    g.text(122,208,"Find a sheltered landing",cream,Font::Button);
    g.text(122,233,"Scout the riverbank or coast.",muted,Font::Body);
    label(297,"Wharf",i18n::trf("{} timber    {} stone",cost[1],cost[2]));
    label(331,"Skiff",i18n::trf("{} timber",Skiff::timber));
    button({42,363,349,41},bank?"Plan near town":"Place on the bank",[this,bank]{
      if(bank)centre(*bank);
      startPlan(Kind::Wharf,true);
    },true,"Build on dry ground near deep water. The marker snaps to a surveyed bank.");
    button({42,414,349,39},"Choose a scout",[this]{setPage(Page::Orders);});
    divider(489);
    g.label(42,520,"SUPPLY THE KITCHEN");
    g.text(42,551,"Build a wharf, then commission a skiff.",cream);
    g.text(42,582,"A fisher works for wages or a share of the catch.",muted,Font::Tiny);
    g.text(42,610,"Each trip can land six to eight fish.",muted,Font::Body);
    g.text(42,638,"Cooks use three fish and one log for six meals.",muted,Font::Tiny);
    button({42,684,349,39},"Check food supplies",[this]{good=Resource::Fish;setPage(Page::Market);});
    return;
  }
  if(std::ranges::find(ports,portId)==ports.end())portId=ports.front();
  const int seat=int(std::ranges::find(ports,portId)-ports.begin()),n=int(ports.size());
  const auto& dock=w.objects[portId];
  stepper({42,181,349,36},i18n::trf("Landing {} of {}",seat+1,n),
       [this,id=ports[(seat+n-1)%n]]{portId=id;},[this,id=ports[(seat+1)%n]]{portId=id;});
  const auto* boat=w.skiff(portId);
  auto act=[this,port=portId](Fishery what){command({Verb::Fishery,int(what),port});};
  button({42,235,170,35},"Find wharf",[this,p=dock.p]{follow=false;centre(p);});
  button({221,235,170,35},"Follow boat",[this]{
    if(auto* b=world().skiff(portId);b&&b->afloat()){
      if(follow&&selected.size()==1&&selected.front()==b->crew){follow=false;return;}
      pick(b->crew);setPage(Page::Docks);centre(b->p);follow=true;
    }
  },follow&&boat&&selected.size()==1&&boat->crew==selected.front(),"Follow the rower until landing",boat&&boat->afloat());
  divider(290);
  g.label(42,315,"CREW & SKIFF");
  if(!dock.complete()){
    label(349,"Building",format("{}%",int(dock.progress()*100)),gold);
    button({42,402,349,40},"Assign a builder",[this]{job=Job::Build;workCategory=2;workOrders=true;setPage(Page::Residents);});
  }else if(!boat){
    g.text(42,354,"The berth is ready.",cream,Font::Button);
    button({42,391,349,42},i18n::trf("Commission skiff    /    {} timber",Skiff::timber),
           [act]{act(Fishery::Launch);},true,"Fit out the boat at the wharf using a paid shift.",
           side().stock[1]>=Skiff::timber&&std::ranges::count(w.boats,session.local,&Skiff::owner)<Skiff::perTown);
    g.text(42,459,"Each town can work up to four skiffs.",muted,Font::Body);
  }else{
    const auto state=boat->stage==Sailing::Fitting?i18n::trf("Fitting out   {}%",100-100*boat->remaining/Skiff::fitting):
      std::string(i18n::tr(boat->stage==Sailing::Moored?boat->hold?"Tied up":boat->crew?"Boarding":"At the quay":
      boat->stage==Sailing::Outward?"Rowing out":boat->stage==Sailing::Nets?"Hauling nets":"Returning"));
    label(348,boat->crew?residentName(boat->crew):std::string(i18n::tr("Skiff")),state,gold);
    label(381,"On board",i18n::trf("{} / {} fish",boat->cargo,Skiff::capacity));
    label(413,"Landed",i18n::trf("{} fish   /   {} trips",boat->landed,boat->trips),green);
    button({42,443,170,38},"Pick water",[this]{fieldCursor(Verb::Fishery);},false,
           "Choose a known reach of open water. Crews find their own fishing grounds by default.",
           boat->stage!=Sailing::Inward);
    button({221,443,170,38},boat->hold?"Resume":"Return & hold",[act,hold=boat->hold]{
      act(hold?Fishery::Resume:Fishery::Return);
    },false,"Bring the crew and their catch ashore before standing down");
  }
  divider(498);
  label(527,"Fish in stores",std::to_string(town().granary[Resource::Fish]),gold);
  g.text(42,559,"Three fish and one log make six meals.",muted);
  button({42,587,170,37},"Hire a fisher",[this]{job=Job::Fish;workCategory=2;workOrders=true;setPage(Page::Residents);});
  button({221,587,170,37},"Set wages",[this]{workGroup=1;setPage(Page::Contracts);});
  button({42,636,170,38},"Food prices",[this]{good=Resource::Fish;setPage(Page::Market);});
  button({221,636,170,38},"Plan wharf",[this]{startPlan(Kind::Wharf,true);});
  g.text(42,715,"Rest a depleted fishing ground to let it recover.",muted,Font::Tiny);
}
} // namespace battle::rts
