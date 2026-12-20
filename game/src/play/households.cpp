#include "council.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
std::string Council::activity(const Resident& r,const Object& u)const{
  if(r.trip.active())return r.trip.stage==Journey::Meeting?"Visiting neighbours":
      r.trip.stage==Journey::Inward?"Returning home":"Visiting another town";
  if(r.post.duty==Duty::Shelter)return u.inside?"Sheltered":"Seeking shelter";
  if(r.agreement.training())return u.inside?"Training":"Going to train";
  if(r.directed&&!u.enemy&&!r.visit.active()&&!r.agreement.active()){
    if(r.equipping&&irregular(r.fieldRole)){
      if(u.order.task==Task::Move)return "Collecting supplies";
      return r.fieldRole==FieldRole::Club?"Shaping a club":"Filling stone pouch";
    }
    if(r.equipping)return "Waiting for equipment";
    if(u.order.task==Task::Move)return r.fieldRole==FieldRole::Scout?"Scouting":"Marching";
    if(u.order.task==Task::AttackMove)return "Advancing";
    if(u.order.task==Task::Patrol)return "Patrolling";
    if(u.levy){
      if(u.arms.weapon==Resource::Pebble)return i18n::trf("Thrower   {} left",u.stones);
      if(u.arms.weapon==Resource::Stick)return "Club militia";
      if(!weapon(u.arms.weapon))return "Unarmed militia";
      return "On militia duty";
    }
  }
  if(military(u.kind)&&u.swing>=0)return "Fighting";
  if(military(u.kind)&&r.post.duty!=Duty::None)return std::string(name(r.post.duty));
  if(r.visit.active()&&!r.agreement.active())return std::string(name(r.visit.action));
  if(u.inside&&!r.agreement.active())return "At home";
  if(u.enemy||u.swing>=0)return "In combat";
  if(military(u.kind))return "On watch";
  if(u.order.task==Task::Deposit)return "Returning";
  if(u.inside)return "Working inside";
  if(r.job==Job::Fish)return u.afloat?"Fishing":"Walking to the wharf";
  if(r.job==Job::Explore)return r.agreement.publicWork()?"Surveying the site":"Exploring";
  if(u.order.task==Task::Garrison)return r.agreement.active()?"Going to work":"Heading home";
  if(!r.agreement.active()&&u.order.task==Task::Idle)return "At rest";
  return std::string(name(u.order.task));
}
std::string Council::goodsOwner(const Resident& r)const{
  auto& a=r.agreement;
  if(a.personal())return residentName(r.id);
  if(a.client)return i18n::trf("Family {}",a.client);
  if(a.share)return std::string(i18n::tr(r.job==Job::Cook?"Town & family":"Town & worker"));
  if(a.publicWork())return std::string(i18n::tr("Town stores"));
  auto& v=r.visit;
  if(v.active()){
    if(v.action==Allocation::Restock&&v.buyer)return i18n::trf("Family {}",v.buyer);
    switch(v.action){
      case Allocation::Grant:case Allocation::ProvisionHome:return std::string(i18n::tr("Town stores"));
      case Allocation::Restock:case Allocation::Buy:return std::string(i18n::tr("Held for family"));
      case Allocation::Sell:case Allocation::Neighbour:case Allocation::Deposit:return residentName(r.id);
      default:return i18n::trf("Family {}",town().families[r.family].id);
    }
  }
  if(military(world().objects[r.id].kind))return std::string(i18n::tr(r.privateWeapon()?"Personal weapon":"Town weapon"));
  return "-";
}
void Council::overview(){
  auto& t=town();
  auto& w=world();
  const bool leading=page==Page::Leader;
  const auto* incumbent=t.find(t.leader.resident);
  heading(leading?"Town leader":"Town overview",leading?Mark::Laurel:Mark::Castle,leading&&!incumbent?576.f:701.f);
  button({42,177,170,33},"Overview",[this]{setPage(Page::Town);},!leading,"Town needs and errands   1");
  button({221,177,170,33},incumbent?i18n::trf("Leader   {}",residentName(incumbent->id)):std::string(i18n::tr("Appoint leader")),
    [this]{setPage(Page::Leader);},leading,"Choose a leader, goals, incentives, taxes and penalties");
  if(leading){leadership();return;}
  int children=0,housed=0,hungry=0,uneasy=0;
  for(auto& f:t.families){
    children+=int(f.children.size());housed+=w.valid(f.house);hungry+=f.hunger>0;uneasy+=f.memory>25;
  }
  int civic=0,paid=0,privateWork=0,guard=0;
  for(auto& r:t.adults){
    civic+=r.agreement.pact==Pact::Service;
    paid+=r.agreement.pact==Pact::Wage;
    privateWork+=r.agreement.personal()||r.agreement.pact==Pact::Household;
    guard+=military(w.objects[r.id].kind);
  }
  g.label(42,233,"HOUSEHOLDS");
  label(259,"Residents",i18n::trf("{} adults   /   {} {}",t.adults.size(),children,i18n::tr(children==1?"child":"children")));
  label(283,"Families housed",i18n::trf("{} of {}",housed,t.families.size()),housed==int(t.families.size())?green:gold);
  label(307,"Missing meals",i18n::trf("{} families",hungry),hungry?red:green);
  label(331,"Fear of raids",uneasy?i18n::trf("{} families",uneasy):std::string(i18n::tr("Calm")),uneasy?red:green);
  divider(352);
  g.label(42,374,"WORK TODAY");
  label(400,"Public work",i18n::trf("{} paid   /   {} civic",paid,civic));
  label(425,"Personal & private orders",std::to_string(privateWork));
  label(450,"Trained defenders",i18n::trf("{}    /    {} responding",guard,t.watchReport(w,session.local).responders));
  hit({42,438,349,25},[this]{roster=true;setPage(Page::Watch);},"Inspect the watch roster");
  divider(472);
  int siteId=0;
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner==session.local&&b.alive()&&!b.complete()){siteId=id;break;}
  }
  g.label(42,496,siteId?"UNDER CONSTRUCTION":"TOWN PRIORITY");
  if(incumbent){
    g.text(391,496,i18n::trf("Trust {}%",t.leader.trust),t.leader.trust<40?red:gold,Font::Tiny,Aln::Right);
    hit({285,481,106,28},[this]{setPage(Page::Leader);},"Review trust and the daily goal");
  }
  if(siteId){
    const auto& b=w.objects[siteId];float fraction=b.progress();
    label(535,objectName(b.kind),format("{}%",int(fraction*100)),gold);
    g.rect({42,555,349,7},blue);g.rect({42,555,349*fraction,7},gold);
    hit({40,518,351,53},[this,siteId]{if(world().valid(siteId))centre(world().objects[siteId].p);},"Locate this project");
  }else{
    Resource highest=Resource::Food;
    for(auto item:goods)if(t.market.wanted[item]>t.market.wanted[highest])highest=item;
    if(int missing=t.market.wanted[highest])label(537,"Largest shortage",format("{} {}",missing,i18n::tr(name(highest))),gold);
    else label(537,"Stores","Targets met",green);
  }
  g.text(42,584,name(t.charter),gold,Font::Body);
  hit({42,568,166,30},[this]{setPage(Page::Contracts);},"Review the town charter and wages");
  g.text(391,584,t.market.open?"Trading":"Awaiting a market",t.market.open?green:muted,Font::Body,Aln::Right);
  hit({219,568,172,30},[this]{setPage(Page::Market);},"Inspect local supply and demand");
  errandCard();
  button({42,741,169,35},"Households",[this]{openFamily(0);},false,"Family food, heat and savings   U");
  button({222,741,169,35},"Town watch",[this]{roster=false;setPage(Page::Watch);},false,"Defend the settlement   G");
  button({42,693,169,39},"View residents",[this]{setPage(Page::Residents);});
  button({222,693,169,39},"Plan a project",[this]{setPage(Page::Projects);},true);
}
void Council::work(){
  auto& t=town();
  heading("Work & pay",Mark::Laurel,693);
  g.label(42,190,"SOCIAL CONTRACT");
  static constexpr const char* titles[]{"Shared duty","Paid work","Common stores"};
  for(int i=0;i<3;i++){
    button({42+i*118.f,210,113,38},titles[i],[this,i]{command({Verb::Charter,i});},int(t.charter)==i);
  }
  static constexpr const char* rules[]{"First unbonused shift earns a meal.","Every public job needs a funded wage.","Three civic shifts can earn meal shares."};
  static constexpr const char* details[]{"Meal shares can cover a cash shortfall.","Hiring waits when coins run short.","Families can claim emergency meals."};
  g.text(42,272,rules[int(t.charter)],cream);
  g.text(42,296,details[int(t.charter)],muted);
  g.label(42,335,"WORK");
  g.label(208,335,"PAY",brass,Aln::Middle);
  g.label(333,335,"BONUS",brass,Aln::Middle);
  int first=workGroup?int(Job::Shepherd):1;
  int end=workGroup?int(Job::Explore):int(Job::Shepherd);
  for(int i=first;i<end;++i){
    float y=367+(i-first)*36.f;
    Job j=Job(i);
    int base=j==Job::Build?1:j==Job::Trade?3:2;
    g.text(42,y,name(j),cream,Font::Bold);
    g.text(208,y,i18n::trf(base+t.bonus[i]==1?"{} coin":"{} coins",base+t.bonus[i]),gold,Font::Body,Aln::Middle);
    auto alter=[this,i](int delta){command({Verb::Pledge,i,std::clamp(town().bonus[i]+delta,0,5)});};
    stepper({276,y-14,115,28},std::to_string(t.bonus[i]),[alter]{alter(-1);},[alter]{alter(1);});
  }
  button({42,673,169,32},"Town & watch",[this]{workGroup=0;},!workGroup);
  button({222,673,169,32},"Farms & crafts",[this]{workGroup=1;},workGroup);
  divider(713);
  label(733,"Reserved by the town",i18n::trf("{} coins   /   {} meals",t.heldCoins,t.heldMeals));
  g.text(42,763,"Bonuses attract workers to new contracts.",muted,Font::Tiny);
}
} // namespace battle::rts
