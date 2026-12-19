#include "council.hpp"
namespace battle::rts {
using namespace ink;
using std::format;
namespace {
constexpr Kind projectsList[]{Kind::House,Kind::Farm,Kind::Market,Kind::Depot,Kind::Forge,Kind::Barracks,
                             Kind::Range,Kind::Tower,Kind::Wall};
constexpr const char* uses[]{"Houses a family of up to four people.","Grows food for public contracts.",
    "Enables household sales and trade routes.","Opens a nearby seam for ore gathering.",
    "Turns four ore and two wood into armour.","Prepares an equipped resident for watch.",
    "Trains archers using armour and six wood.","Guards nearby streets and increases sight.",
    "Closes a gap in the town's defences."};
}
void Council::market(){
  auto& t=town();auto& m=t.market;
  heading("Supply & trade",Mark::Coin,701);
  int market=world().nearest(session.local,side().capital,Kind::Market);
  g.label(42,190,"GOOD");
  for(int i=0;i<3;i++)
    g.label(225+i*69.f,190,std::array{"NEED","OFFER","PRICE"}[i],brass,Aln::Middle);
  for(int i=0;i<5;i++){
    Resource item=goods[i];float y=220+i*35.f;
    Box row{37,y-16,358,32};
    if(item==good||row.has(mouse))g.rect(row,item==good?light:blue,.72f);
    if(item==good)g.rect({37,y-16,3,32},gold);
    g.text(46,y,name(item),item==good?gold:cream,Font::Bold);
    int shortage=m.wanted[item]+m.household[item];
    g.text(225,y,std::to_string(shortage),shortage?red:dim,Font::Bold,Aln::Middle);
    g.text(294,y,std::to_string(m.offered[item]),m.offered[item]?green:dim,Font::Bold,Aln::Middle);
    g.text(363,y,std::to_string(m.price[item]),gold,Font::Bold,Aln::Middle);
    hit(row,[this,item]{good=item;},format("{} needed by town, {} by families. Price in coins per unit.",
        m.wanted[item],m.household[item]));
  }
  divider(386);
  auto target=[this](Resource item,int delta){
    int max=item==Resource::Kit?32:item==Resource::Gold?200:500;
    command({Verb::Reserve,int(item),std::clamp(town().market.goal[item]+delta,0,max)});
  };
  int unit=good==Resource::Kit?1:good==Resource::Ore?4:10;
  g.text(42,412,format("{} target",name(good)),cream);
  stepper({249,397,142,30},std::to_string(m.goal[good]),[=,this]{target(good,-unit);},[=,this]{target(good,unit);});
  g.text(42,450,"Coin reserve",cream);
  stepper({249,435,142,30},std::to_string(m.goal[Resource::Gold]),[target]{target(Resource::Gold,-5);},
          [target]{target(Resource::Gold,5);});
  divider(479);
  g.label(42,505,market?"TRADE ROUTES":"MARKET REQUIRED");
  button({260,489,131,32},m.automatic?"Auto trading":"Manual trade",
    [this]{command({Verb::TradePolicy,!town().market.automatic});},m.automatic,"Allow automatic surplus exports");
  g.text(42,542,"Load",muted);
  stepper({95,527,112,30},std::to_string(amount),[this]{amount=std::max(1,amount-1);},
          [this]{amount=std::min(18,amount+1);});
  g.text(222,542,"Ask",muted);
  stepper({267,527,124,30},std::to_string(ask),[this]{ask=std::max(1,ask-1);},[this]{ask=std::min(25,ask+1);});
  if(m.request.quantity){
    g.text(42,590,format("Waiting for {} {} {}",m.request.buy?"purchase of":"sale of",m.request.quantity,
      name(m.request.good)),cream,Font::Tiny);
    button({307,572,84,35},"Cancel",[this,market]{command({Verb::Cancel,0,0,{},{market}});},false,"Cancel a waiting shipment",market>0);
  }else{
    button({42,572,169,36},format("Buy for {}",amount*m.postBuy[good]),
      [this,market]{command({Verb::Buy,int(good),amount,{},{market}});},false,
      "Pay at the trading post. The trader brings the goods home.",market>0);
    button({222,572,169,36},format("Sell for {}",amount*m.postSell[good]),
      [this,market]{command({Verb::Sell,int(good),amount,{},{market}});},false,
      "Send goods to the trading post. The buyer's payment travels back.",market>0);
  }
  auto own=m.listings[session.local];
  button({42,619,349,36},own.serial?format("Withdraw {} {} at {} each",own.quantity,name(own.good),own.price):
    format("List {} {} at {} each",amount,name(good),ask),
    [this,market,own]{
      if(own.serial)command({Verb::Withdraw,0,own.serial,{},{market}});
      else command({Verb::Offer,int(good),amount,{},{market},false,ask});
    },false,"Reserve public goods for players who have discovered this market",market>0);
  g.label(42,682,"OTHER TOWNS");
  std::vector<int> slots;
  for(int i=0;i<players;i++)if(i!=session.local&&m.listings[i].serial)slots.push_back(i);
  if(slots.empty()){
    g.text(42,716,"No offers from discovered markets.",muted);
    g.text(42,753,market?"Scout to meet more trading partners.":"Complete a market to send traders.",gold);
  }else{
    int i=slots[partner%slots.size()];
    auto lot=m.listings[i];
    auto text=world().config.slots[i].name;
    g.text(42,717,format("{}   /   {} {}",text,lot.quantity,name(lot.good)),cream,Font::Bold);
    button({42,741,109,33},"Next offer",[this]{++partner;},false,{},slots.size()>1);
    button({160,741,231,33},format("Collect for {} coins",lot.quantity*lot.price),
      [this,i,market,lot]{command({Verb::TakeOffer,i,lot.serial,{},{market}});},true,
      "Dispatch a trader to the seller's market",market&&!m.request.quantity);
  }
}
void Council::projects(){
  heading("Projects",Mark::House,687);
  g.label(42,192,"BUILDING");
  g.label(388,192,"PUBLIC COST",brass,Aln::Right);
  for(int i=0;i<int(std::size(projectsList));i++){
    Kind k=projectsList[i];
    float y=226+36.f*i;
    Box b{38,y-16,357,32};
    if(plan==k||b.has(mouse))g.rect(b,plan==k?light:blue,.9f);
    g.text(44,y,objectName(k),plan==k?gold:cream,Font::Bold);
    auto cost=spec(k).cost;
    std::string summary=cost[1]?format("{} wood",cost[1]):"";
    if(cost[2])summary+=format("   {} stone",cost[2]);
    g.text(388,y,summary,side().canPay(cost)?green:red,Font::Body,Aln::Right);
    hit(b,[this,k]{plan=plan==k?Kind::Count:k;follow=false;},uses[i]);
  }
  divider(542);
  button({42,560,170,37},"Submit plan",[this]{queue=true;},queue,"Collect missing materials before breaking ground");
  button({222,560,169,37},"Fund now",[this]{queue=false;},!queue,"Spend the full cost out of public stores now");
  auto& plans=town().plans;
  g.label(42,622,format("WAITING   {} / {}",plans.size(),TownView::planLimit));
  if(plans.empty()){
    g.text(42,663,"Choose a building and click on clear land.",cream);
    g.text(42,696,"Plans raise demand for missing supplies.",muted);
    g.text(42,721,"Town workers start when funds are ready.",muted);
  }else{
    for(int i=0;i<int(plans.size());i++){
      int col=i/3;float x=42+col*177.f,y=644+38.f*(i%3);
      auto pending=plans[i];
      button({x,y,133,32},objectName(pending.kind),[this,pending]{centre(pending.site);},false,"Show planned site");
      button({x+136,y,33,32},"x",[this,i]{command({Verb::CancelPlan,i});},false,"Remove this plan");
    }
  }
}
void Council::accounts(){
  auto& t=town();
  heading("Accounts",Mark::Laurel,692);
  label(192,"Available treasury",format("{} coins",side().stock[3]),gold);
  label(222,"Promised payments",format("{} coins   /   {} meals",t.heldCoins,t.heldMeals));
  int purses=0,held=0;
  for(auto& f:t.families){purses+=f.coins;held+=f.held;}
  label(252,"Private purses",format("{} coins   /   {} held",purses,held),green);
  label(282,"Trade receipts",format("{} coins   /   {} trips",side().earned,side().trips));
  divider(308);
  g.label(42,337,"RECENT ACTIVITY");
  int pages=std::max(1,(int(t.history.size())+6)/7);
  ledgerPage=std::clamp(ledgerPage,0,pages-1);
  for(int n=0;n<7;n++){
    int i=int(t.history.size())-1-n-ledgerPage*7;
    if(i<0)break;
    auto& h=t.history[i];
    float y=370+n*50.f;
    auto title=h.resident?residentName(h.resident):"Town";
    g.text(42,y,format("{}   /   {}",title,name(h.reason)),cream,Font::Bold);
    if(h.coins)g.text(390,y,format("{} coins",h.coins),gold,Font::Bold,Aln::Right);
    std::string detail=h.family?format("House {}",h.family):"Town";
    if(h.otherFamily)detail+=format(" to {}",h.otherFamily);
    if(h.ticket)detail+=format("   #{}",h.ticket);
    if(h.quantity){
      auto action=h.reason==Entry::Built||h.reason==Entry::Repaired;
      if(action)detail+=format("   {:.1f}s on site",h.quantity*tickSeconds);
      else if(h.reason!=Entry::Wages)detail+=format("   {} {}",h.quantity,name(h.good));
    }
    g.text(42,y+20,detail,muted,Font::Tiny);
    g.text(390,y+20,format("{}s ago",(world().tick-h.tick)/tickRate),dim,Font::Tiny,Aln::Right);
    if(h.resident&&world().valid(h.resident))
      hit({42,y-11,350,44},[this,id=h.resident]{pick(id);},"Inspect this resident");
  }
  button({42,730,102,36},"Newer",[this]{--ledgerPage;},false,{},ledgerPage>0);
  button({289,730,102,36},"Older",[this]{++ledgerPage;},false,{},ledgerPage<pages-1);
  g.text(216,748,format("{} of {}",ledgerPage+1,pages),muted,Font::Body,Aln::Middle);
}
} // namespace battle::rts
