#include "council.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
std::string payment(const Agreement& a){
  if(a.pact==Pact::Personal)return "Keeps the goods";
  if(a.pact==Pact::Service)return "1 meal for family";
  if(a.coins)return format("{} coin{}",a.coins,a.coins>1?"s":"");
  return "No active terms";
}
std::string activity(const Resident& r,const Object& u){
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
void Council::overview(){
  auto& t=town();
  auto& w=world();
  heading("Town overview",Mark::Castle,615);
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
  g.label(42,192,"HOUSEHOLDS");
  label(224,"Residents",format("{} adults   /   {} children",t.adults.size(),children));
  label(251,"Families housed",format("{} of {}",housed,t.families.size()),housed==int(t.families.size())?green:gold);
  label(278,"Missing meals",format("{} families",hungry),hungry?red:green);
  label(305,"Fear of raids",uneasy?format("{} families",uneasy):"Calm",uneasy?red:green);
  divider(332);
  g.label(42,359,"WORK TODAY");
  label(392,"Public work",format("{} paid   /   {} civic",paid,civic));
  label(421,"Personal & private orders",std::to_string(privateWork));
  label(450,"Trained defenders",std::to_string(guard));
  divider(476);
  int siteId=0;
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner==session.local&&b.alive()&&!b.complete()){siteId=id;break;}
  }
  g.label(42,504,siteId?"UNDER CONSTRUCTION":"TOWN PRIORITY");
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
  label(595,"Charter",name(t.charter),gold);
  label(622,"Market",t.market.open?"Trading":"Awaiting a market",t.market.open?green:muted);
  button({42,649,169,39},"View residents",[this]{setPage(Page::Residents);});
  button({222,649,169,39},"Plan a project",[this]{setPage(Page::Projects);},true);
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
  auto cycle=[this](int delta){
    auto& adults=town().adults;
    if(adults.empty())return;
    int n=int(adults.size());
    auto i=int(person()-adults.data());
    pick(adults[(n+i+delta)%n].id);
    if(follow)centre(world().objects[selected.front()].p);
  };
  button({42,180,33,36},"<",[cycle]{cycle(-1);});
  button({358,180,33,36},">",[cycle]{cycle(1);});
  g.text(218,196,format("{}   /   House {}",residentName(r->id),f.id),cream,Font::Button,Aln::Middle);
  g.text(217,230,format("{} of {}     {} selected",1+int(r-t.adults.data()),t.adults.size(),selected.size()),muted,Font::Tiny,Aln::Middle);
  label(262,r->job==Job::Auto?"Activity":name(r->job),activity(*r,u),gold);
  label(290,"Agreement",military(u.kind)?"Town watch":name(a.pact));
  std::string owner=a.personal()?residentName(r->id):a.client?format("House {}",a.client):a.publicWork()?"Town stores":"-";
  label(318,"Goods belong to",owner,a.personal()||a.client?green:cream);
  label(346,"Payment",payment(a));
  std::string load=u.load?format("{} {}",u.load,name(u.cargo)):"Empty";
  if(harvest(r->job)&&a.active())load=format("{} / {} {}",u.load,a.quota,name(a.good));
  label(374,"Carrying",load);
  divider(397);
  g.label(42,421,"PERSONAL STORES");
  for(int n=0;n<5;n++){
    auto item=goods[n];float x=42+n*71.f;
    g.text(x,449,name(item),muted,Font::Tiny);
    g.text(x,472,std::to_string(r->possessions[item]),cream,Font::Button);
  }
  divider(495);
  label(521,"Family purse",format("{} coins   /   {} held",f.coins,f.held),gold);
  label(548,"Household",format("{} meals   /   {} children",f.pantry,f.children.size()));
  label(575,"Home",w.valid(f.house)?format("House {}",f.id):"Waiting for a home");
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
  stepper({42,678,168,36},name(job),[this]{job=Job(job==Job::Build?int(Job::Archer):int(job)-1);},
    [this]{job=Job(job==Job::Archer?1:int(job)+1);});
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
  for(int i=1;i<int(Job::Explore);++i){
    float y=367+(i-1)*36.f;
    Job j=Job(i);
    int base=j==Job::Build?1:j==Job::Trade?3:2;
    g.text(42,y,name(j),cream,Font::Bold);
    g.text(208,y,format("{} coins",base+t.bonus[i]),gold,Font::Body,Aln::Middle);
    auto alter=[this,i](int delta){command({Verb::Pledge,i,std::clamp(town().bonus[i]+delta,0,5)});};
    stepper({276,y-14,115,28},std::to_string(t.bonus[i]),[alter]{alter(-1);},[alter]{alter(1);});
  }
  divider(681);
  label(707,"Reserved by the town",format("{} coins   /   {} meals",t.heldCoins,t.heldMeals));
  g.text(42,738,"A bonus draws residents to new contracts.",muted);
  g.text(42,760,"Existing terms stay fixed until settlement.",muted);
}
} // namespace battle::rts
