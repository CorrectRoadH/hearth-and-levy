#include "council.hpp"
#include "town/ambitions.hpp"
#include "ui/i18n.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
std::string payment(const Resident& r){
  const auto& a=r.agreement;
  if(a.pact==Pact::Personal)return std::string(i18n::tr("Keeps the goods"));
  if(a.share){
    if(r.job==Job::Sow)return std::string(i18n::tr("1 crop at harvest"));
    if(r.job==Job::Cook)return std::string(i18n::tr("1 family meal when cooked"));
    if(r.job==Job::Fish)return std::string(i18n::tr("1 fish on landing"));
    return i18n::trf("1 {} on delivery",i18n::tr(name(a.good)));
  }
  if(a.pact==Pact::Service)return std::string(i18n::tr("1 meal for family"));
  if(a.coins)return i18n::trf(a.coins>1?"{} coins":"{} coin",a.coins);
  return std::string(i18n::tr("Off duty"));
}
}

namespace {
using enum Job;
struct TradeChoice {
  Job role;
  Kind site;
  const char* task;
};
constexpr TradeChoice land[]{
  {Food,Kind::Count,"Gather berries or bring in a ripe crop."},
  {Sow,Kind::Farm,"Plant the next crop on an empty field."},
  {Timber,Kind::Count,"Fell trees and deliver logs to the town."},
  {Stone,Kind::Count,"Work a nearby stone outcrop."},
  {Ore,Kind::Depot,"Extract ore close to an operating mine."},
  {Shepherd,Kind::Pasture,"Shear the flock when its wool grows back."}
};
constexpr TradeChoice crafts[]{
  {Cook,Kind::Town,"Cook grain, peas or fish for the town."},
  {Smith,Kind::Forge,"Make weapons and protective clothing."},
  {Weave,Kind::Weaver,"Turn wool into cloth or prepare dyes."},
  {Tan,Kind::Tannery,"Cure hides with bark for leather."},
  {Tailor,Kind::Tailor,"Make clothing for a funded order."}
};
constexpr TradeChoice townJobs[]{
  {Build,Kind::Count,"Build foundations and repair damage."},
  {Trade,Kind::Market,"Take a cart on a funded trading route."},
  {Watch,Kind::Barracks,"Train with a sword or war spear."},
  {Archer,Kind::Range,"Draw a bow or make one with six timber."},
  {Fish,Kind::Wharf,"Fit out a skiff and land fresh fish."}
};
constexpr std::span<const TradeChoice> roles[]{land,crafts,townJobs};
constexpr const char* groups[]{"Land","Crafts","Town"};
}
void Council::residents(){
  auto& t=town();
  auto& w=world();
  auto r=person();
  heading("Residents",Mark::Person,r?(workOrders?682.f:644.f):152.f);
  if(!r){g.text(42,198,"No living adult residents.",muted);return;}
  auto& f=t.families[r->family];
  auto& a=r->agreement;
  auto& u=w.objects[r->id];
  residentPicker(*r,180);
  button({42,226,170,34},"Daily life",[this]{workOrders=false;},!workOrders);
  button({221,226,170,34},"Work orders",[this]{workOrders=true;},workOrders,
         "Set a role for the selection or return to household routines");
  std::vector<int> group=selected.empty()?std::vector<int>{r->id}:selected;
  if(workOrders){residentOrders(*r,group);return;}
  const bool assigned=t.errand.active()&&t.errand.resident==r->id;
  const bool envoy=r->post.duty==Duty::Expedition&&envoysOut();
  auto status=envoy?"Envoy under safe passage":activity(*r,u);
  auto role=r->job==Job::Auto?objectName(u.kind):std::string(name(r->job));
  g.mark(military(u.kind)?Mark::Shield:Mark::Person,{57,300},26,gold);
  g.text(80,289,fit(role,175),cream,Font::Button);
  g.text(80,312,fit(status,285,Font::Body),gold);
  g.text(390,289,i18n::trf("{} of {}",1+int(r-t.adults.data()),t.adults.size()),muted,Font::Tiny,Aln::Right);
  auto& v=r->visit;
  const bool errand=v.active()&&!a.active();
  if(assigned){
    label(351,"Town errand",fit(errandTitle(),222),green);
    hit({42,338,349,26},[this]{setPage(Page::Town);},errandHint());
  }else label(351,"Working for",a.conscripted?"Extra duty":military(u.kind)?"Town watch":
              a.personal()?"Self":a.client?"Another household":a.publicWork()?name(a.pact):
              errand?"Household":"Own schedule");
  label(378,military(u.kind)?"Equipment":"Goods belong to",fit(goodsOwner(*r),195),a.personal()||a.client?green:cream);
  auto pay=military(u.kind)?(r->unpaidSince?std::string(i18n::tr("Overdue")):i18n::trf("{} coins per 30 s",2+t.bonus[int(r->job)])):
    errand?(v.payment?i18n::trf("{} coins held",v.payment):std::string(i18n::tr("No charge"))):payment(*r);
  if(errand&&v.action==Allocation::Restock&&v.buyer)
    pay=i18n::trf("{} coins held, 1 for delivery",v.payment);
  const int bonus=a.premium+(assigned?t.errand.reserved():0);
  if(bonus){
    if(!a.active()&&!military(u.kind))pay=i18n::trf("{} coins reserved",bonus);
    else pay+="   "+i18n::trf("+ {} bonus",bonus);
    hit({42,395,349,26},{},i18n::trf("Shift bonus {}   /   Errand bonus {}   /   Paid on completion",
                                  a.premium,assigned?t.errand.reserved():0));
  }
  auto payFont=g.length(pay,Font::Bold)>264?Font::Tiny:Font::Bold;
  g.text(42,405,"Payment",muted);
  g.text(391,405,fit(pay,264,payFont),r->unpaidSince?red:cream,payFont,Aln::Right);
  std::string load=u.load?format("{} {}",u.load,i18n::tr(name(u.cargo))):std::string(i18n::tr("Empty"));
  if(r->post.spoils)load=i18n::trf("{} {} for town stores",r->post.spoils,i18n::tr(name(t.war.reason)));
  if(harvest(r->job)&&a.active())load=format("{} / {} {}",u.load,a.quota,i18n::tr(name(a.good)));
  label(432,"Carrying",fit(load,228));
  divider(454);
  auto recent=ambitionClue(t,*r);
  g.label(42,476,"HOUSEHOLD");
  auto family=t.provisions(w)[r->family];
  g.text(391,476,i18n::trf("{} coins    {} meals",f.coins,family.meals.stored),
         f.hunger?red:cream,Font::Bold,Aln::Right);
  std::string home=w.valid(f.house)?i18n::trf("{}   /   {} {}",objectName(w.objects[f.house].kind),
      f.children.size(),i18n::tr(f.children.size()==1?"child":"children")):std::string(i18n::tr("Looking for a home"));
  g.text(42,502,fit(home,348,Font::Body),muted);
  hit({42,462,349,54},[this,id=f.id]{openFamily(id);},
      i18n::trf("{} coins held for purchases. Open the family home.",family.held));
  if(!recent.empty()){
    g.mark(Mark::Laurel,{50,534},16,brass);
    g.text(67,534,fit(recent,322,Font::Body),gold);
    hit({42,519,349,30},[this]{setPage(Page::Accounts);},"Recent activity in the town ledger");
  }else g.text(42,534,i18n::trf("Work preference    {}",i18n::tr(name(r->choice))),muted);
  button({42,564,84,36},"Home",[this,id=f.id]{openFamily(id);},false,"Food, heat, children and savings");
  button({132,564,86,36},"Items",[this]{stores(Store::Personal);},false,"Open personal inventory");
  button({224,564,84,36},"Clothing",[this]{setPage(Page::Clothing);},false,"Clothes and orders");
  button({314,564,77,36},"Skills",[this]{setPage(Page::Skills);},false,"Life skills and inheritance   L");
  divider(614);
  bool ready=std::ranges::none_of(group,[&](int id){auto p=t.find(id);return !p||t.committed(*p);});
  button({42,627,108,36},follow?"Following":"Follow",[this,id=r->id]{
    follow=!follow;
    if(follow&&world().valid(id))centre(world().objects[id].p);
  },follow,"Track this resident   F");
  button({158,627,115,36},"Own time",[this,group]{command({Verb::TimeOff,int(Job::Auto),0,{},group});},
    r->freeUntil>w.tick&&r->preference==Job::Auto,"Thirty seconds of personal work for the selection",ready);
  button({281,627,110,36},"Explore",[this,group]{command({Verb::TimeOff,int(Job::Explore),0,{},group});},
    r->freeUntil>w.tick&&r->preference==Job::Explore,"Ask the selection to scout. Fear can keep people close.",ready);
  button({42,678,170,39},"Field orders   B",[this,group]{
    selected=group;setPage(Page::Orders);
  },false,"Fight bare-handed, improvise weapons or train for a role.");
  button({221,678,170,39},"First person    V",[this,id=r->id]{viewControl.request(id);},true,
    onDelivery(*r)?"Wait for this soldier to finish the delivery.":
    viewControl.supported()?"Walk, work and fight as this resident. V returns to town.":"First person requires hardware ray tracing.",viewControl.supported()&&!onDelivery(*r));
}

void Council::residentOrders(const Resident& r,const std::vector<int>& group){
  const auto& t=town();
  const auto& w=world();
  const bool committed=std::ranges::any_of(group,[&](int id){
    auto p=t.find(id);return !p||t.committed(*p);
  });
  auto canTrain=[&](Job role){
    return std::ranges::all_of(group,[&](int id){return jobAllowed(role,w.personSeed(id));});
  };
  g.label(42,292,group.size()==1?std::string(i18n::tr("ASSIGNMENT")):i18n::trf("{} SELECTED",group.size()));
  g.text(391,292,r.freeUntil>w.tick?i18n::trf("Own time   {} s",(r.freeUntil-w.tick+tickRate-1)/tickRate):
      std::string(i18n::tr(name(r.choice))),green,Font::Bold,Aln::Right);
  g.text(42,321,group.size()>1?"Orders apply to everyone selected.":"A role takes effect after current deliveries.",muted);
  for(int i=0;i<3;++i)button({42+i*118.f,346,113,35},groups[i],[this,i]{
    workCategory=i;job=roles[i].front().role;
  },workCategory==i);
  auto choices=roles[workCategory];
  const auto* current=&choices.front();
  int n=0;
  for(auto trade:choices){
    if(trade.role==job)current=&choices[n];
    const bool eligible=canTrain(trade.role);
    button({42+178.f*(n%2),396+42.f*(n/2),171,35},name(trade.role),
           [this,role=trade.role]{job=role;},trade.role==job,
           eligible?trade.task:"This selection cannot use the required equipment.",eligible);
    ++n;
  }
  divider(528);
  g.text(42,553,fit(current->task,348,Font::Body),cream);
  const bool eligible=canTrain(job);
  bool missing=current->site!=Kind::Count&&!w.count(session.local,current->site);
  if(job==Job::Watch&&t.emergencyDrill(w,session.local))missing=false;
  auto hint=committed?std::string("A supply mission must finish first."):
    !eligible?std::string("Choose residents who can use this equipment."):
    missing?i18n::trf("Waiting for a {}",objectName(current->site)):
    job==Job::Watch&&!battle::rts::canTrain(t,r,job)?std::string("Waiting for a sword or spear"):
    job==Job::Archer&&!battle::rts::canTrain(t,r,job)&&side().stock[1]<bowTimber?std::string("Waiting for a bow or 6 timber"):
    t.market.office.resident&&job!=Job::Trade&&std::ranges::find(group,t.market.office.resident)!=group.end()?
      std::string("This will end the trader appointment."):std::string("The town funds each shift as it opens.");
  g.text(42,582,fit(hint,349,Font::Body),committed||!eligible?red:missing?gold:muted);
  button({42,611,169,38},missing?"Reserve role":"Assign role",[this,group]{command({Verb::Assign,int(job),0,{},group});},
      true,"Keep this role until released. Jobs still need a workplace, inputs and pay.",eligible&&!committed);
  button({222,611,169,38},"Automatic",[this,group]{command({Verb::Release,0,0,{},group});},
      false,"Return everyone selected to the household schedule",!committed);
  button({42,660,169,36},"Recall delivery",[this,group]{command({Verb::Stop,0,0,{},group});},false,
      "Recall the current load and settle with the owner",!committed);
  if(harvest(job))
    button({222,660,169,36},"Gather privately",[this,group]{command({Verb::TimeOff,int(job),0,{},group});},
      false,"Gather for personal use for 30 seconds",!committed);
  else if(missing)
    button({222,660,169,36},"Plan workplace",[this,k=current->site]{startPlan(k,true);},false,"Choose the site on the map");
  else if(job==Job::Watch||job==Job::Archer)
    button({222,660,169,36},"Town watch",[this]{roster=true;setPage(Page::Watch);});
  else
    button({222,660,169,36},"Work & pay",[this]{setPage(Page::Contracts);});
  button({42,713,349,36},"Back to daily life",[this]{workOrders=false;});
}
} // namespace battle::rts
