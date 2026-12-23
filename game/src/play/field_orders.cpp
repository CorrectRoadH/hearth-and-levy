#include "council.hpp"
#include "item_art.hpp"
#include "town/armoury.hpp"
#include "town/perimeter.hpp"
#include "town/siege.hpp"

namespace battle::rts {
using namespace ink;
using std::format;

void Council::chooseGroup(int type){
  std::vector<int> people;
  for(const auto& r:town().adults){
    if(!canDirect(r.id))continue;
    const auto& actor=world().objects[r.id];
    if(type==1&&(military(actor.kind)||actor.levy))continue;
    if(type==2&&!ownSoldier(r.id))continue;
    if(people.size()<maxSelection)people.push_back(r.id);
  }
  if(people.empty()){session.message("No residents in that group.");return;}
  activeGroup=-1;
  selected=std::move(people);
  site=selected.front();
  follow=drag=mapDrag=pan=false;
  setPage(Page::Orders);
}

void Council::field(FieldOrder order,Point p,int target){
  std::vector<int> people;
  for(int id:selected)if(canDirect(id)){
    if(order==FieldOrder::Arm&&target>=int(FieldRole::Sword)&&target<=int(FieldRole::Archer)&&
       !jobAllowed(target==int(FieldRole::Archer)?Job::Archer:Job::Watch,world().personSeed(id)))continue;
    people.push_back(id);
  }
  if(people.empty()){session.message("Select eligible residents first.");return;}
  // Keep an ordinary accompanied worker's release shortcut intact. Field
  // orders settle busy shifts and return public equipment through the host.
  if(order==FieldOrder::Release&&std::ranges::none_of(people,[this](int id){
       const auto* r=town().find(id);return r->directed||r->equipped.borrowed||ownSoldier(id);
     }))command({Verb::Release,0,0,{},people});
  else command({Verb::FieldOrder,int(order),target,p,people});
}
void Council::fieldCursor(Verb action){
  setPage(Page::None);
  follow=false;
  manoeuvre=action;
}

void Council::orders(){
  const auto& t=town();
  int n=0,working=0,trained=0,armed=0,eligible=0,waiting=0,drilling=0,levied=0;
  int readyCrew=0,station=0,bows=0,blades=0,spears=0,scouts=0;
  bool needsRange=false,needsBarracks=false;
  std::array<int,3> styles{};
  int clubs=0,missiles=0,preparing=0,throwers=0;
  for(int id:selected)if(canDirect(id)){
    auto& u=world().objects[id];
    auto& r=*t.find(id);
    ++n;
    readyCrew+=siegeEligible(world(),r);
    if(!station)station=siegePost(world(),r);
    bows+=u.arms.weapon==Resource::Bow;
    spears+=u.arms.weapon==Resource::WarSpear;
    blades+=u.arms.weapon==Resource::Sword;
    scouts+=r.fieldRole==FieldRole::Scout;
    if(irregular(r.fieldRole))++styles[int(r.fieldRole)-int(FieldRole::Brawler)];
    clubs+=u.stick();
    missiles+=u.stones;
    throwers+=u.stone();
    preparing+=r.equipping&&irregular(r.fieldRole);
    if(r.equipping&&!r.agreement.training()){
      needsRange|=r.fieldRole==FieldRole::Archer;
      needsBarracks|=r.fieldRole==FieldRole::Sword||r.fieldRole==FieldRole::Spear;
    }
    trained+=military(u.kind);
    levied+=u.levy;
    armed+=weapon(u.arms.weapon);
    eligible+=jobAllowed(Job::Watch,world().personSeed(id));
    working+=!r.directed&&!military(u.kind)&&(r.visit.active()||r.fitting||u.inside||r.agreement.active()||r.freeUntil>world().tick);
    drilling+=r.agreement.training();
    waiting+=r.equipping&&!r.agreement.training();
  }
  const bool ready=n>0;
  heading("Field orders",Mark::Swords,693);
  for(int i=0;i<3;++i){
    button({42+118.f*i,180,112,36},std::array{"Everyone","Civilians","Under arms"}[i],
           [this,i]{chooseGroup(i);},false,std::array{"Select every adult, even indoors   Ctrl + A",
           "People outside the militia and watch","Select the watch and militia, including couriers"}[i]);
  }
  const Box banner{42,225,349,59};
  g.rect(banner,blue,.54f);
  g.mark(Mark::Flag,{67,244},23,brass);
  const auto heading=n==1?residentName(selected.front()):n?format("{} selected",n):"Choose a group";
  g.text(88,244,heading,cream,Font::Button);
  if(n)g.text(376,244,format("{} armed",armed),gold,Font::Bold,Aln::Right);
  g.text(57,268,n?format("{} civilians    /    {} militia    /    {} trained",n-trained-levied,levied,trained):
      "Drag around people or choose a group above",muted,Font::Body);

  button({42,291,221,38},"Raise militia   [M]",[this]{field(FieldOrder::Muster);},ready,
      "Leave work immediately. Bring personal arms and wait for your orders.",ready);
  button({269,291,122,38},"Stand down",[this]{field(FieldOrder::Release);},false,
      "Return borrowed equipment and resume ordinary life   [R]",ready);
  g.text(42,345,working?format("Interrupting {} on duty can cost family trust.",working):
      "Militia stay under your command until released.",working?red:muted,Font::Tiny);
  divider(359);
  g.label(42,378,"FIGHTING STYLE");
  g.text(391,378,format("{} can train",eligible),muted,Font::Tiny,Aln::Right);
  for(int i=0;i<3;++i){
    const auto role=std::array{FieldRole::Brawler,FieldRole::Club,FieldRole::Thrower}[i];
    const char* title=std::array{"Fists","Clubs","Stones"}[i];
    const char* hint=std::array{"Brawl immediately with empty hands. No supplies required.",
        "Take a club or shape one from a piece of wood. No training yard needed.",
        "Throw stones by hand. One piece of stone fills a pouch of six."}[i];
    Box b{42+i*118.f,394,112,38};
    const bool active=ready&&styles[i]==n;
    button(b,"",[this,role]{field(FieldOrder::Arm,{},int(role));},active,hint,ready);
    hits.back().label=title;
    if(i)g.portrait(int(i==1?Resource::Stick:Resource::Pebble),{b.x+22,b.y+19},37,ready?1.f:.48f);
    else g.mark(Mark::Person,{b.x+22,b.y+19},19,active?dark:ready?gold:dim);
    g.text(b.x+42,b.y+19,title,active?dark:ready?cream:dim,Font::Bold);
  }
  for(int i=0;i<4;++i){
    const auto type=std::array{FieldRole::Sword,FieldRole::Spear,FieldRole::Archer,FieldRole::Scout}[i];
    const auto item=std::array{Resource::Sword,Resource::WarSpear,Resource::Bow,Resource::Count}[i];
    const Box b{42+88.f*i,438,84,66};
    const bool allowed=type==FieldRole::Scout?ready:eligible>0;
    const char* title=std::array{"Sword","Spear","Archer","Scout"}[i];
    const char* hint=std::array{"Take a sword and available shield to the barracks or armoury",
        "Train with a two-handed spear at the barracks or armoury",
        "Make or draw a bow and train at the range or armoury",
        "Travel light with greater sight and 12% faster movement"}[i];
    button(b,"",[this,type]{field(FieldOrder::Arm,{},int(type));},false,hint,allowed);
    hits.back().label=title;
    if(item==Resource::Count)g.mark(Mark::Eye,{b.x+42,460},29,allowed?gold:dim);
    else{
      g.portrait(int(item),{b.x+33,460},40,allowed?1.f:.48f);
      g.text(b.x+59,461,std::to_string(t.armoury[item]),t.armoury[item]?cream:dim,Font::Bold,Aln::Middle);
    }
    g.text(b.x+42,491,title,allowed?cream:dim,Font::Bold,Aln::Middle);
  }
  bool hall=world().count(session.local,Kind::Armoury)>0;
  const bool needYard=!hall&&((needsRange&&!world().count(session.local,Kind::Range))||
      (needsBarracks&&!world().count(session.local,Kind::Barracks)));
  if(needYard){
    button({42,512,349,31},"Plan an armoury to begin training",
        [this]{startPlan(Kind::Armoury,true);},true,"Build an armoury or the training yard for this role.");
  }else{
    const auto status=preparing?format("{} collecting supplies. New orders interrupt.",preparing):
        waiting||drilling?format("{} drilling    /    {} waiting for equipment",drilling,waiting):
        styles[2]||throwers?format("Clubs {}     Throwers {}     Stones left {}",clubs,throwers,missiles):
        clubs||styles[0]?format("Clubs {}     Unarmed {}     Other arms {}",clubs,n-armed,armed-clubs):
        armed||scouts?format("Swords {}    Spears {}    Bows {}    Scouts {}",blades,spears,bows,scouts):
        "One wood makes a club. One stone gives six throws.";
    g.text(42,528,fit(status,349,Font::Tiny),waiting?gold:muted,Font::Tiny);
  }
  divider(546);
  g.label(42,567,"ON THE FIELD");
  g.text(391,567,"Right click to move or attack",muted,Font::Tiny,Aln::Right);
  for(int i=0;i<6;++i){
    const char* title=std::array{"Move","Attack","Advance","Patrol","Hold","Recall"}[i];
    const char* hint=std::array{"Choose ground and march without engaging","Click an enemy to pursue or ground to advance",
      "Fight on the way to a point   Ctrl + right click","Set a route from here to the next point   [P]",
      "Defend this position   [H]","Return to the town centre   Ctrl + [R]"}[i];
    button({42+88.f*(i%4),585+42.f*(i/4),84,36},title,[this,i]{
      if(i>=4)field(i==4?FieldOrder::Hold:FieldOrder::Recall);
      else fieldCursor(std::array{Verb::FieldOrder,Verb::Target,Verb::AttackMove,Verb::Patrol}[i]);
    },i==1&&ready,hint,ready);
  }
  const bool flag=side().rallied;
  button({218,627,flag?134.f:172.f,36},flag?"Move flag":"Set rally flag",[this]{fieldCursor(Verb::Rally);},false,
         "New soldiers and a raised militia walk to this flag by themselves.");
  if(flag){
    const Box away{356,627,34,36};
    button(away,"",[this]{command({Verb::Rally,0});},false,"Take the rally flag down");
    hits.back().label="Take the flag down";
    g.mark(Mark::Cross,away.centre(),12,cream);
  }
  const auto perimeter=curtainProgress(world(),session.local);
  const auto note=perimeter.total?format("{}   {} / {} built    {}",perimeter.extension?"Outer ward":"Perimeter",
      perimeter.complete,perimeter.total,several(perimeter.gates,"gate")):"Watch posts and patrol routes";
  if(station){
    auto& object=world().objects[station];
    const auto caption=object.kind==Kind::Ram?format("Find ram     {} / {} HP",object.hp,object.maxHp):
      format("Assembling ram     {} s left",(object.amount+tickRate-1)/tickRate);
    button({42,669,349,36},caption,[this,station]{
      if(world().valid(station)){follow=false;centre(world().objects[station].p);}
    },true,"Select any crew member to move the ram. Stand down to disband its crew.");
  }else if(trained>=3||hall){
    auto bill=spec(Kind::Ram).cost;
    const bool capable=hall&&readyCrew>=3&&side().canPay(bill);
    button({42,669,159,36},hall?"Build ram":"Plan armoury",[this,hall]{
      if(!hall){startPlan(Kind::Armoury,true);return;}
      command({Verb::Train,int(Kind::Ram),0,{},selected});
    },capable,"A ram takes three selected soldiers at the armoury. Its crew stays on the town roll.",!hall||capable);
    const auto costText=readyCrew<3?format("{} / 3 available soldiers",readyCrew):
       format("{} wood   {} gold",bill[1],bill[3]);
    g.text(391,687,costText,capable?cream:muted,Font::Tiny,Aln::Right);
  }else g.text(42,688,fit(note,349,Font::Body),muted,Font::Body);
  button({42,713,111,43},"Armoury",[this]{setPage(Page::Armoury);},false,"Buy, borrow or order a specific article");
  button({160,713,112,43},"Watch",[this]{roster=false;setPage(Page::Watch);},false,"Staff the permanent guard   [G]");
  button({279,713,112,43},"War council",[this]{setPage(Page::War);},false,"Shortages, diplomacy and war powers   Shift + [G]");
}

void Council::armoury(){
  const auto& t=town();
  const Resident* r=person();
  heading("Armoury",Mark::Helmet,694);
  if(!r){g.text(42,200,"No residents");return;}
  residentPicker(*r,178);
  const auto& f=t.families[r->family];
  const int id=r->id;
  const auto& eq=r->equipped;
  const auto& u=world().objects[id];
  const bool hall=world().count(session.local,Kind::Armoury)>0;
  const bool market=world().count(session.local,Kind::Market)>0;
  g.label(42,239,"TOWN STOCK");
  g.text(391,239,format("Purse {}   /   Family {}",r->pocket,several(f.coins,"coin")),gold,Font::Body,Aln::Right);
  for(int i=0;i<int(std::size(militaryGoods));++i){
    auto item=militaryGoods[i];
    Box b{42+88.f*(i%4),257+80.f*(i/4),84,75};
    const bool active=article==item;
    button(b,"",[this,item]{article=item;},active,portraits::purpose(item));
    hits.back().label=name(item);
    g.portrait(int(item),{b.x+34,b.y+26},51);
    auto tint=active?dark:cream;
    g.text(b.x+62,b.y+26,std::to_string(t.armoury[item]),tint,Font::Bold,Aln::Middle);
    g.text(b.x+42,b.y+60,std::array{"Sword","Spear","Bow","Shield","Hide","Quilted","Mail","Plate"}[i],tint,Font::Tiny,Aln::Middle);
  }
  const auto item=article;
  int price=t.market.price[item],goal=t.market.goal[item];
  const bool have=eq.pieces.has(item),loan=eq.loan(item);
  const int inBag=r->possessions[item];
  bool fits=canEquip(people::bodyFor(world().personSeed(id)),item);
  auto issue=[this,id,item](Ordnance mode,int rate=0){
    Command c{Verb::Ordnance,int(mode),int(item),{},mode==Ordnance::Commission?std::vector<int>{}:std::vector<int>{id}};
    c.rate=rate;
    command(std::move(c));
  };
  const bool stock=t.armoury[item]>0;
  g.text(42,436,name(item),cream,Font::Button);
  g.text(391,436,several(price,"coin")+" each",gold,Font::Bold,Aln::Right);
  const auto state=r->visit.active()?std::string(name(r->visit.action)):
      have?(loan?"On loan from town":"Equipped from own bag"):!fits?"Can own this item only":format("{} in personal bag",inBag);
  g.text(42,462,fit(state,346,Font::Body),have?green:muted,Font::Body);
  const bool free=!r->visit.active()&&!r->equipping&&!u.controlled()&&!r->agreement.training()&&!u.enemy;
  button({42,485,170,36},loan?"Return loan":"Borrow",[issue,loan]{issue(loan?Ordnance::Return:Ordnance::Borrow);},
         false,"Walk to the armoury. Loaned goods still belong to the town.",hall&&free&&(loan||(!have&&stock&&fits)));
  button({220,485,171,36},have&&!loan?"Put away":"Equip owned",
         [issue,have]{issue(have?Ordnance::Stow:Ordnance::Equip);},false,"Move between personal belongings and equipment",
         !r->agreement.active()&&fits&&!loan&&free&&(have||inBag));
  button({42,527,170,36},"Buy for self",[issue,price]{issue(Ordnance::Purchase,price);},false,
         "Spend personal coins at the market",free&&stock&&market&&price>0&&r->pocket>=price);
  button({220,527,171,36},"Buy for home",[issue,price]{issue(Ordnance::Household,price);},false,
         "Use family savings and deliver to the household chest",free&&stock&&market&&price>0&&f.house&&f.coins>=price+f.policy.savings);
  divider(583);
  g.label(42,609,"STOCK TARGET");
  stepper({232,591,159,36},std::to_string(goal),
      [issue,goal]{issue(Ordnance::Commission,std::max(0,goal-1));},
      [issue,goal]{issue(Ordnance::Commission,std::min(32,goal+1));});
  Inventory inputs;
  armRecipe(item)->materials(inputs,1);
  std::string recipe;
  for(auto input:{Resource::Wood,Resource::Ore,Resource::Hide,Resource::Cloth,Resource::Leather})
    if(inputs[input])recipe+=format("{}{} {}",recipe.empty()?"":"   /   ",inputs[input],name(input));
  g.text(42,648,fit(recipe,348),cream,Font::Bold);
  g.text(42,675,!hall?"Build an armoury to lend individual items.":!market?"Open a market for private purchases.":
         "The smith and trader replenish this reserve.",muted,Font::Tiny);
  button({42,711,170,42},hall?"Find armoury":"Plan armoury",[this,hall]{
    if(!hall){startPlan(Kind::Armoury,true);return;}
    int id=world().nearest(session.local,side().capital,Kind::Armoury);
    if(id)centre(world().objects[id].p);
  },!hall);
  button({220,711,171,42},"Field orders",[this]{setPage(Page::Orders);});
}
} // namespace battle::rts
