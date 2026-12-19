#include "council.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
std::string payment(const Resident& r){
  const auto& a=r.agreement;
  if(a.pact==Pact::Personal)return "Keeps the goods";
  if(a.share){
    if(r.job==Job::Sow)return "1 crop at harvest";
    if(r.job==Job::Cook)return "1 family meal when cooked";
    return format("1 {} on delivery",name(a.good));
  }
  if(a.pact==Pact::Service)return "1 meal for family";
  if(a.coins)return format("{} coin{}",a.coins,a.coins>1?"s":"");
  return "No active terms";
}
std::string activity(const Resident& r,const Object& u){
  if(r.post.duty==Duty::Shelter)return u.inside?"Sheltered":"Seeking shelter";
  if(r.agreement.kit)return u.inside?"Training":"Going to train";
  if(military(u.kind)&&u.swing>=0)return "Fighting";
  if(military(u.kind)&&r.post.duty!=Duty::None)return std::string(name(r.post.duty));
  if(r.visit.active()&&!r.agreement.active())return std::string(name(r.visit.action));
  if(u.inside&&!r.agreement.active())return "At home";
  if(u.enemy||u.swing>=0)return "In combat";
  if(military(u.kind))return "On watch";
  if(u.order.task==Task::Deposit)return "Returning";
  if(u.inside)return "Working inside";
  if(r.job==Job::Explore)return "Exploring";
  if(!r.agreement.active()&&u.order.task==Task::Idle)return "At rest";
  return std::string(name(u.order.task));
}
}
std::string Council::goodsOwner(const Resident& r)const{
  auto& a=r.agreement;
  if(a.personal())return residentName(r.id);
  if(a.client)return format("Family {}",a.client);
  if(a.share)return r.job==Job::Cook?"Town & family":"Town & worker";
  if(a.publicWork())return "Town stores";
  auto& v=r.visit;
  if(v.active()){
    if(v.action==Allocation::Restock&&v.buyer)return format("Family {}",v.buyer);
    switch(v.action){
      case Allocation::Grant:case Allocation::ProvisionHome:return "Town stores";
      case Allocation::Restock:case Allocation::Buy:return "Held for family";
      case Allocation::Sell:case Allocation::Neighbour:case Allocation::Deposit:return residentName(r.id);
      default:return format("Family {}",town().families[r.family].id);
    }
  }
  if(military(world().objects[r.id].kind))return r.personalKit?"Personal kit":"Town kit";
  return "-";
}
void Council::overview(){
  auto& t=town();
  auto& w=world();
  const bool leading=page==Page::Leader;
  const auto* incumbent=t.find(t.leader.resident);
  heading(leading?"Town leader":"Town overview",leading?Mark::Laurel:Mark::Castle,701);
  button({42,177,170,33},"Overview",[this]{setPage(Page::Town);},!leading,"Town needs and errands   1");
  button({221,177,170,33},incumbent?"Leader   "+residentName(incumbent->id):"Appoint leader",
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
  label(259,"Residents",format("{} adults   /   {} {}",t.adults.size(),children,children==1?"child":"children"));
  label(283,"Families housed",format("{} of {}",housed,t.families.size()),housed==int(t.families.size())?green:gold);
  label(307,"Missing meals",format("{} families",hungry),hungry?red:green);
  label(331,"Fear of raids",uneasy?format("{} families",uneasy):"Calm",uneasy?red:green);
  divider(352);
  g.label(42,374,"WORK TODAY");
  label(400,"Public work",format("{} paid   /   {} civic",paid,civic));
  label(425,"Personal & private orders",std::to_string(privateWork));
  label(450,"Trained defenders",format("{}    /    {} responding",guard,t.watchReport(w,session.local).responders));
  hit({42,438,349,25},[this]{roster=true;setPage(Page::Watch);},"Inspect the watch roster");
  divider(472);
  int siteId=0;
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner==session.local&&b.alive()&&!b.complete()){siteId=id;break;}
  }
  g.label(42,496,siteId?"UNDER CONSTRUCTION":"TOWN PRIORITY");
  if(incumbent){
    g.text(391,496,format("Trust {}%",t.leader.trust),t.leader.trust<40?red:gold,Font::Tiny,Aln::Right);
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
    if(int missing=t.market.wanted[highest])label(537,"Largest shortage",format("{} {}",missing,name(highest)),gold);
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
void Council::residents(){
  auto& t=town();
  auto& w=world();
  auto r=person();
  heading("Residents",Mark::Person,695);
  if(!r){g.text(42,198,"No living adult residents.",muted);return;}
  auto& f=t.families[r->family];
  auto& a=r->agreement;
  auto& u=w.objects[r->id];
  const bool assigned=t.errand.active()&&t.errand.resident==r->id;
  residentPicker(*r,180);
  g.text(217,230,format("{} of {}     {} selected",1+int(r-t.adults.data()),t.adults.size(),selected.size()),muted,Font::Tiny,Aln::Middle);
  const bool envoy=r->post.duty==Duty::Expedition&&envoysOut();
  label(262,r->job==Job::Auto?"Activity":name(r->job),envoy?"Envoy under safe passage":activity(*r,u),gold);
  if(assigned){
    label(290,"Town errand",fit(errandTitle(),239),green);
    hit({42,277,349,26},[this]{setPage(Page::Town);},errandHint()+"   Review the errand and its bonus.");
  }else label(290,"Agreement",a.conscripted?"Extra duty":military(u.kind)?"Town watch":name(a.pact));
  auto& v=r->visit;
  bool errand=v.active()&&!a.active();
  label(318,military(u.kind)?"Equipment":"Goods belong to",goodsOwner(*r),a.personal()||a.client?green:cream);
  auto pay=military(u.kind)?(r->unpaidSince?std::string("Overdue"):format("{} coins per 30 s",2+t.bonus[int(r->job)])):
    errand?(v.payment?format("{} coins held",v.payment):std::string("No charge")):payment(*r);
  if(errand&&v.action==Allocation::Restock&&v.buyer)
    pay=format("{} coins held, 1 for delivery",v.payment);
  const int bonus=a.premium+(assigned?t.errand.reserved():0);
  if(bonus){
    if(!a.active()&&!military(u.kind))pay=format("{} coins reserved",bonus);
    else pay+=format("   + {} bonus",bonus);
    hit({42,333,349,26},{},format("Shift bonus {}   /   Errand bonus {}   /   Paid on completion",
                                  a.premium,assigned?t.errand.reserved():0));
  }
  const auto payFont=g.length(pay,Font::Bold)>267?Font::Tiny:Font::Bold;
  g.text(42,346,"Payment",muted);
  g.text(391,346,fit(pay,267,payFont),r->unpaidSince?red:cream,payFont,Aln::Right);
  std::string load=u.load?format("{} {}",u.load,name(u.cargo)):"Empty";
  if(r->post.spoils)load=format("{} {} for town stores",r->post.spoils,name(t.war.reason));
  if(harvest(r->job)&&a.active())load=format("{} / {} {}",u.load,a.quota,name(a.good));
  label(374,"Carrying",load);
  divider(397);
  button({42,407,111,35},"Inventory",[this]{stores(Store::Personal);},false,"Personal belongings and clothes");
  button({160,407,113,35},"Home",[this,id=f.id]{openFamily(id);},false,"Manage family supplies and open the chest");
  button({280,407,111,35},"Life Skills",[this]{setPage(Page::Skills);},false,"See ranks, practice and inheritance   L");
  button({42,450,96,35},"Clothing",[this]{setPage(Page::Clothing);},false,"Request clothing from a tailor");
  button({145,450,130,35},"First person   V",[this,id=r->id]{viewControl.request(id);},viewControl.active(),
    onDelivery(*r)?"Wait for this soldier to finish the delivery.":
    viewControl.supported()?"Walk, work and fight as this resident. V returns to town.":"First person requires hardware ray tracing.",viewControl.supported()&&!onDelivery(*r));
  if(military(u.kind))button({282,450,109,35},"Town watch",[this]{roster=true;setPage(Page::Watch);});
  else button({282,450,109,35},"Farms",[this]{setPage(Page::Fields);},false,"Plan the next sowing");
  divider(495);
  auto house=t.provisions(w)[r->family];
  label(521,"Family purse",format("{} coins   /   {} held",f.coins,house.held),gold);
  hit({42,504,349,84},[this,id=f.id]{openFamily(id);},"View household supplies and spending");
  label(548,"Household",format("{} meals   /   {} {}",house.meals.stored,f.children.size(),f.children.size()==1?"child":"children"));
  label(575,"Home",w.valid(f.house)?format("{} {}",objectName(w.objects[f.house].kind),f.id):"Waiting for a home");
  label(602,"Assigned work",r->freeUntil>w.tick?format("Own time   {}s",(r->freeUntil-w.tick+19)/tickRate):
                    std::string(name(r->choice)),green);
  std::vector<int> group=selected.empty()?std::vector<int>{r->id}:selected;
  button({42,627,108,36},follow?"Following":"Follow",[this,id=r->id]{
    follow=!follow;
    if(follow&&world().valid(id))centre(world().objects[id].p);
  },follow,"Track this resident   F");
  button({158,627,115,36},"Own time",[this,group]{command({Verb::TimeOff,int(Job::Auto),0,{},group});},
    false,"Thirty seconds for personal work or household orders");
  button({281,627,110,36},"Explore",[this,group]{command({Verb::TimeOff,int(Job::Explore),0,{},group});},
    false,"Suggest an outing beyond the town. Fear can keep residents close.");
  stepper({42,678,168,36},name(job),[this]{job=Job(job==Job::Build?int(Job::Cook):int(job)-1);},
    [this]{job=Job(job==Job::Cook?1:int(job)+1);});
  button({221,678,80,36},"Assign",[this,group]{command({Verb::Assign,int(job),0,{},group});},true,
    "Reserve this role for the selection once current deliveries are home");
  button({309,678,82,36},"Release",[this,group]{command({Verb::Release,0,0,{},group});},false,"Return to the household schedule");
  button({42,729,169,38},"Gather privately",[this,group]{command({Verb::TimeOff,int(job),0,{},group});},
    false,"Suggest a personal food, timber, quarry or ore trip",harvest(job));
  button({222,729,169,38},"Recall load",[this,group]{command({Verb::Stop,0,0,{},group});},false,
    "Return goods to their owner and settle the current contract");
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
    g.text(208,y,format("{} coin{}",base+t.bonus[i],base+t.bonus[i]==1?"":"s"),gold,Font::Body,Aln::Middle);
    auto alter=[this,i](int delta){command({Verb::Pledge,i,std::clamp(town().bonus[i]+delta,0,5)});};
    stepper({276,y-14,115,28},std::to_string(t.bonus[i]),[alter]{alter(-1);},[alter]{alter(1);});
  }
  button({42,673,169,32},"Town & watch",[this]{workGroup=0;},!workGroup);
  button({222,673,169,32},"Farms & crafts",[this]{workGroup=1;},workGroup);
  divider(713);
  label(733,"Reserved by the town",format("{} coins   /   {} meals",t.heldCoins,t.heldMeals));
  g.text(42,763,"Bonuses attract workers to new contracts.",muted,Font::Tiny);
}
} // namespace battle::rts
