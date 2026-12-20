#include "council.hpp"
#include "ui/i18n.hpp"
#include <span>
namespace battle::rts {
using namespace ink;
using std::format;
namespace {
struct Project { Kind kind; std::string_view use; };
constexpr Project townPlans[]{
  {Kind::House,"Four beds and a private chest for 32 goods."},
  {Kind::Hall,"Five beds and room for 64 goods."},
  {Kind::Manor,"Six beds and room for 108 goods."},
  {Kind::Farm,"Plant wheat, barley or peas. Click the field to choose."},
  {Kind::Market,"Trade with households and other towns."},
  {Kind::Pasture,"Raise sheep for wool and hides."},
  {Kind::Wharf,"Choose a surveyed riverbank or coast. A skiff takes 24 more timber."}};
constexpr Project crafts[]{
  {Kind::Weaver,"Turn three wool into two cloth or make dye."},
  {Kind::Tannery,"Turn one hide and one wood into three leather."},
  {Kind::Tailor,"Sew garments in the cut requested by each resident."},
  {Kind::Depot,"Open a nearby seam for ore gathering."},
  {Kind::Forge,"Turn timber, ore, leather and cloth into equipment."},
  {Kind::Armoury,"Issue individual loans and train militia."}};
constexpr Project militaryPlans[]{
  {Kind::Barracks,"Train soldiers with a sword or war spear."},
  {Kind::Range,"Train with a bow. A bowyer can make one with six timber."},
  {Kind::Tower,"Guard nearby streets and increase sight."},
  {Kind::Wall,"Stone holds longer. Drag a line to extend a wall."},
  {Kind::Palisade,"Quick timber defence. Drag to build up to 16 sections."},
  {Kind::Gate,"Spans two sections. Opens for traffic and closes under threat."}};

// Resolve the household only on click. The book can change between
// drawing the shortage and opening the normal allocation menu.
int recipient(const TownView& t,const World& w,Resource good){
  auto supplies=t.provisions(w);
  int id=0,largest=0;
  for(const auto& r:t.adults){
    if(r.visit.active()||r.fitting||!w.valid(r.id)||t.families[r.family].policy.trade==Shopping::Closed)continue;
    int missing=supplies[r.family].forGood(good).shortage();
    if(missing>largest){id=r.id;largest=missing;}
  }
  return id;
}
}
void Council::market(){
  const auto& t=town();
  const auto& m=t.market;
  const auto& w=world();
  const int market=w.nearest(session.local,side().capital,Kind::Market);
  std::array<int,players> sellers{};
  int offers=0;
  for(int i=0;i<players;++i)
    if(i!=session.local&&m.listings[i].serial)sellers[offers++]=i;
  heading("Supply & trade",Mark::Coin,market||offers?701.f:586.f);
  constexpr Resource basics[]{Resource::Food,Resource::Wood,Resource::Stone,Resource::Ore};
  constexpr Resource clothing[]{Resource::Wool,Resource::Cloth,Resource::Hide,Resource::Leather,Resource::Dye};
  constexpr Resource weaponsAndShield[]{Resource::Sword,Resource::WarSpear,Resource::Bow,Resource::Shield,Resource::Stick,Resource::Pebble};
  const std::array<std::span<const Resource>,5> shelves{basics,clothing,ingredients,weaponsAndShield,protection};
  const int category=protective(good)?4:armament(good)||improvised(good)?3:ingredient(good)?2:good>=Resource::Wool?1:0;
  for(int i=0;i<5;++i)button({42+i*71.f,175,66,32},std::array{"Stores","Cloth","Kitchen","Arms","Armour"}[i],
    [this,item=shelves[i].front()]{good=item;},category==i);
  g.label(42,226,"GOOD");
  for(int i=0;i<4;++i)
    g.label(178+i*61.f,226,std::array{"STOCK","NEED","OFFER","PRICE"}[i],brass,Aln::Middle);
  for(int i=0;i<int(shelves[category].size());i++){
    Resource item=shelves[category][i];float y=249+i*(category==3?24.f:category==4?22.f:28.f);
    Box row{37,y-(category==4?11.f:12.f),358,category==3?24.f:category==4?22.f:27.f};
    if(item==good||row.has(mouse))g.rect(row,item==good?light:blue,.72f);
    if(item==good)g.rect({37,y-13,3,27},gold);
    g.portrait(int(item),{58,y},29);
    g.text(81,y,fit(std::string(name(item)),81),item==good?gold:cream,Font::Bold);
    int shortage=m.wanted[item]+m.household[item];
    int stock=t.balance(side(),item);
    g.text(178,y,std::to_string(stock),stock?cream:dim,Font::Bold,Aln::Middle);
    g.text(239,y,shortage?std::to_string(shortage):"-",shortage?red:dim,Font::Bold,Aln::Middle);
    g.text(300,y,m.offered[item]?std::to_string(m.offered[item]):"-",m.offered[item]?green:dim,Font::Bold,Aln::Middle);
    g.text(361,y,std::to_string(m.price[item]),gold,Font::Bold,Aln::Middle);
    hit(row,[this,item]{good=item;},i18n::trf("{} in town stores. Town needs {}, families need {}. Offers include private goods. Local price in coins.",
        stock,m.wanted[item],m.household[item]));
  }
  if(category==2){
    button({42,352,170,28},"Manage fields",[this]{setPage(Page::Fields);});
    button({221,352,170,28},"Fishing",[this]{setPage(Page::Docks);});
  }else if(category==4)button({42,352,349,28},"Loans & purchases",[this]{article=good;setPage(Page::Armoury);});
  else if(!category)button({42,352,349,28},"Trade pacts & travel",[this]{setPage(Page::Relations);});
  divider(386);
  auto target=[this](Resource item,int delta){
    int max=armament(item)?32:item==Resource::Gold?200:500;
    command({Verb::Reserve,int(item),std::clamp(town().market.goal[item]+delta,0,max)});
  };
  int unit=good>=Resource::Sword?1:good==Resource::Ore?4:10;
  g.text(42,412,i18n::trf("{} target",i18n::tr(name(good))),cream);
  stepper({249,397,142,30},std::to_string(m.goal[good]),[=,this]{target(good,-unit);},[=,this]{target(good,unit);});
  g.text(42,450,"Coin reserve",cream);
  stepper({249,435,142,30},std::to_string(m.goal[Resource::Gold]),[target]{target(Resource::Gold,-5);},
          [target]{target(Resource::Gold,5);});
  divider(479);
  button({42,489,208,32},m.office.resident?i18n::trf("Trader   /   {}",residentName(m.office.resident)):std::string(i18n::tr("Appoint trader")),
    [this]{setPage(Page::Trader);},false,"Choose a resident and set trade priorities   T");
  button({260,489,131,32},m.automatic?"Auto trade on":"Auto trade off",
    [this]{command({Verb::TradePolicy,!town().market.automatic});},m.automatic&&market,
    m.automatic?"Switch to manual shipments. Orders already agreed keep their terms.":
                "Let traders cover shortages and sell surplus stock at an open market.");

  // Household sellers keep their goods. A public shipment can only use
  // physical town stock. A suggested load changes the stepper, never an order.
  const int held=t.balance(side(),good);
  const int need=m.wanted[good];
  const int purse=std::max(0,side().stock[3]-m.goal[Resource::Gold]);
  const int spare=std::min(m.offered[good],std::max(0,held-m.goal[good]));
  const int load=need?std::min({18,need,purse/std::max(1,m.postBuy[good])}):
                 m.household[good]?0:std::min(18,spare);
  std::string outlook=need?i18n::trf("Town needs {} {}",need,i18n::tr(name(good))):
    m.household[good]?i18n::trf("Families need {} {}",m.household[good],i18n::tr(name(good))):
    m.offered[good]?i18n::trf("{} {} on offer",m.offered[good],i18n::tr(name(good))):i18n::trf("{} target met",i18n::tr(name(good)));
  auto advice=[&](float y){
    const bool local=!need&&m.household[good]&&(good==Resource::Food||good==Resource::Wood);
    const bool supply=local&&held&&w.valid(side().base)&&w.objects[side().base].complete();
    const auto quote=need||local?i18n::trf("Post asks {} each",m.postBuy[good]):i18n::trf("Post pays {} each",m.postSell[good]);
    const bool suggest=market&&load&&load!=amount&&!m.request.quantity;
    const auto action=supply?std::string(i18n::tr("Supply family")):suggest?i18n::trf("Set load to {}",load):quote;
    const float width=g.length(action,Font::Tiny);
    g.text(42,y,fit(outlook,338-width,Font::Tiny),need||m.household[good]?cream:muted,Font::Tiny);
    Box note{375-width,y-10,width+16,20};
    if(suggest||supply){
      g.rect(note,note.has(mouse)?light:blue,.85f);
      g.border(note,brass,.7f);
      if(supply)hit(note,[this,item=good]{
        int id=recipient(town(),world(),item);
        auto* r=town().find(id);
        if(!r){openFamily(0);return;}
        pick(id);
        stores(Store::Town);
        bag.menu={item,id,town().families[r->family].house,1,0,403.f};
      },"Review a grant from town stores to a household in need. Nothing moves until you choose an allocation.");
      else hit(note,[this,load]{amount=load;},need?"Select a load using coins above the reserve. Review before buying.":
               "Set a sale from town stock above the target. Review the quote before selling.");
      g.text(383,y,action,gold,Font::Tiny,Aln::Right);
    }else{
      g.text(391,y,action,muted,Font::Tiny,Aln::Right);
    }
  };

  if(!market){
    int siteId=0;
    for(int id:w.structures){
      const auto& b=w.objects[id];
      if(b.alive()&&b.owner==session.local&&b.kind==Kind::Market){siteId=id;break;}
    }
    auto waiting=std::ranges::find(t.plans,Kind::Market,&Proposal::kind);
    const auto cost=spec(Kind::Market).cost;
    bool ready=side().canPay(cost);
    g.label(42,548,siteId?"MARKET CONSTRUCTION":waiting!=t.plans.end()?"MARKET PLANNED":"OPEN A MARKET");
    if(siteId){
      const auto progress=w.objects[siteId].progress();
      g.text(391,548,format("{}%",int(progress*100)),cream,Font::Bold,Aln::Right);
      g.rect({42,566,349,5},blue);
      g.rect({42,566,349*progress,5},gold);
      g.text(42,593,"Shipments can leave once the stalls open.",muted);
      button({42,609,349,36},"Show construction",[this,siteId]{
        if(world().valid(siteId)){centre(world().objects[siteId].p);focusObject(siteId);}
      },true);
    }else{
      for(int i:{1,2}){
        const float x=42+(i-1)*179.f;
        g.portrait(i,{x+14,576},31);
        g.text(x+37,576,i18n::trf(i==1?"{} wood":"{} stone",cost[i]),side().stock[i]>=cost[i]?cream:red,Font::Bold);
      }
      if(waiting!=t.plans.end()){
        g.text(42,599,"Workers will start when this plan is funded.",muted,Font::Tiny);
        button({42,612,349,34},"Show market plan",[this,p=waiting->site]{centre(p);projectGroup=0;setPage(Page::Projects);},true);
      }else if(!ready&&t.plans.size()>=TownView::planLimit){
        g.text(42,599,"Make room for a market in the project queue.",muted,Font::Tiny);
        button({42,612,349,34},"Review projects",[this]{setPage(Page::Projects);},true);
      }else{
        g.text(42,599,ready?"Let families trade and send carts to other towns.":"Workers will gather the missing materials.",muted,Font::Tiny);
        button({42,612,349,34},ready?"Place market":"Plan market",
          [this,ready]{startPlan(Kind::Market,!ready);},true,
          ready?"Choose a clear site to fund construction from town stores.":"Choose a site and add the market to the project queue.");
      }
    }
    advice(663);
    if(!offers)return;
  }else{
    g.text(42,542,"Load",muted);
    stepper({95,527,112,30},std::to_string(amount),[this]{amount=std::max(1,amount-1);},
            [this]{amount=std::min(18,amount+1);});
    auto own=m.listings[session.local];
    if(!own.serial&&held){
      g.text(222,542,"Ask",muted);
      stepper({267,527,124,30},std::to_string(ask),[this]{ask=std::max(1,ask-1);},[this]{ask=std::min(25,ask+1);});
    }else g.text(391,542,own.serial?"Lot listed":"No stock to list",muted,Font::Tiny,Aln::Right);
    advice(569);
    if(m.request.quantity){
      g.text(42,596,i18n::trf("Waiting to {} {} {}",i18n::tr(m.request.buy?"buy":"sell"),m.request.quantity,
        i18n::tr(name(m.request.good))),cream,Font::Tiny);
      button({307,580,84,33},"Cancel",[this,market]{command({Verb::Cancel,0,0,{},{market}});},false,"Cancel a waiting shipment");
    }else{
      auto quote=[this](int price){return i18n::trf(amount*price==1?"{} coin":"{} coins",amount*price);};
      button({42,580,169,33},i18n::trf("Buy for {}",quote(m.postBuy[good])),
        [this,market]{command({Verb::Buy,int(good),amount,{},{market}});},need&&load>=amount,
        "Request a purchase at the trading post. The final price is set when the cart leaves.");
      button({222,580,169,33},i18n::trf("Sell for {}",quote(m.postSell[good])),
        [this,market]{command({Verb::Sell,int(good),amount,{},{market}});},!need&&load>=amount,
        "Send town stock to the trading post. Payment arrives when the cart returns.");
    }
    if(own.serial)button({42,621,349,34},i18n::trf("Withdraw {} {} at {} each",own.quantity,i18n::tr(name(own.good)),own.price),
      [this,market,own]{command({Verb::Withdraw,0,own.serial,{},{market}});},false,"Return the listed goods to town stores.");
    else if(held>=amount)button({42,621,349,34},i18n::trf("List {} {} at {} each",amount,i18n::tr(name(good)),ask),
      [this,market]{command({Verb::Offer,int(good),amount,{},{market},false,ask});},false,
      "Set aside town stock at your asking price. Towns at war cannot trade with each other.");
    else if(held)button({42,621,349,34},i18n::trf("Reduce load to {} in stock",held),[this,held]{amount=held;});
    else button({42,621,349,34},"View town stores",[this]{stores(Store::Town);});
  }
  const bool frontier=w.config.map==Map::Frontier;
  g.label(42,682,frontier?"EXCHANGE BOARD":"OTHER TOWNS");
  const bool atWar=t.war.declared()||t.war.threatened();
  if(frontier||atWar)g.text(42,702,atWar?"Trade with towns at war with us is suspended.":
    "Public offers reveal no troop positions.",atWar?gold:muted,Font::Tiny);
  if(!offers){
    g.text(42,frontier||atWar?729.f:716.f,frontier?"No offers available.":"No offers from discovered markets.",muted);
    g.text(42,753,frontier?"List goods or buy from the trading post.":"Scout to meet more trading partners.",gold);
  }else{
    int i=sellers[partner%offers];
    auto lot=m.listings[i];
    auto text=w.config.slots[i].name;
    if(text.empty())text=std::string(i18n::tr(name(w.config.slots[i].faction)));
    const auto units=format("   /   {} {}",lot.quantity,i18n::tr(name(lot.good)));
    const auto seller=fit(text,349-g.length(units,Font::Bold));
    const float y=frontier||atWar?724.f:717.f;
    g.text(42,y,seller+units,cream,Font::Bold);
    if(seller!=text)hit({42,y-11,349,22},{},text);
    if(offers>1)button({42,741,109,33},"Next offer",[this]{++partner;});
    const int price=lot.quantity*lot.price;
    if(!market||m.request.quantity||price>side().stock[3]){
      const auto state=i18n::tr(!market?"Market needed":m.request.quantity?"Order pending":"Short of coins");
      g.text(391,758,i18n::trf("{}   /   {} coins",state,price),muted,Font::Tiny,Aln::Right);
    }else button({offers>1?160.f:42.f,741,offers>1?231.f:349.f,33},i18n::trf("Collect for {} coins",price),
      [this,i,market,lot]{command({Verb::TakeOffer,i,lot.serial,{},{market}});},true,
      "Dispatch a trader to the seller's market");
  }
}
void Council::projects(){
  heading("Projects",Mark::House,687);
  for(int i=0;i<3;++i)button({42+i*118.f,175,113,32},std::array{"Settlement","Workshops","Defence"}[i],
    [this,i]{projectGroup=i;plan=Kind::Count;},i==projectGroup);
  auto show=[&](std::span<const Project> choices){
    for(int i=0;i<int(choices.size());i++){
    auto k=choices[i].kind;
    if(k==Kind::Wharf&&world().config.map!=Map::Estuary)continue;
    float y=233+i*(choices.size()>6&&world().config.map==Map::Estuary?33.f:39.f);
    Box b{38,y-16,357,32};
    if(plan==k||b.has(mouse))g.rect(b,plan==k?light:blue,.9f);
    g.text(44,y,objectName(k),plan==k?gold:cream,Font::Bold);
    auto cost=spec(k).cost;
    std::string summary=cost[1]?i18n::trf("{} wood",cost[1]):"";
    if(cost[2])summary+=(summary.empty()?"":"   ")+i18n::trf("{} stone",cost[2]);
    g.text(388,y,summary,side().canPay(cost)?green:red,Font::Body,Aln::Right);
    hit(b,[this,k]{startPlan(plan==k?Kind::Count:k,queue);},choices[i].use);
    }
  };
  if(!projectGroup)show(townPlans);else if(projectGroup==1)show(crafts);else show(militaryPlans);
  divider(458);
  if(!projectGroup){
    button({42,479,169,41},"Family chest",[this]{stores(Store::Home);});
    button({222,479,169,41},"Manage fields",[this]{setPage(Page::Fields);});
  }else if(projectGroup==1){
    button({42,479,169,41},"Clothing",[this]{setPage(Page::Clothing);});
    button({222,479,169,41},"Materials",[this]{good=Resource::Cloth;setPage(Page::Market);});
  }else{
    button({42,479,169,41},"Armoury",[this]{setPage(Page::Armoury);});
    button({222,479,169,41},"Town watch",[this]{roster=false;setPage(Page::Watch);},true,"Manage guards, archers and patrols   G");
  }
  divider(542);
  button({42,560,170,37},"Submit plan",[this]{queue=true;},queue,"Collect missing materials before breaking ground");
  button({222,560,169,37},"Fund now",[this]{queue=false;},!queue,"Spend the full cost out of public stores now");
  auto& plans=town().plans;
  g.label(42,622,i18n::trf("WAITING   {} / {}",plans.size(),TownView::planLimit));
  if(plans.empty()){
    g.text(42,663,"Choose a building and click on clear land.",cream);
    g.text(42,696,"Plans raise demand for missing supplies.",muted);
    g.text(42,721,"Town workers start when funds are ready.",muted);
  }else{
    for(int i=0;i<int(plans.size());i++){
      int col=i/3;float x=42+col*177.f,y=644+38.f*(i%3);
      auto pending=plans[i];
      auto title=barrier(pending.kind)?format("{} x{}",objectName(pending.kind),pending.sections):objectName(pending.kind);
      button({x,y,133,32},title,[this,pending]{centre(pending.site);},false,
             barrier(pending.kind)?i18n::trf("{} {} still required",pending.wood()?pending.wood():pending.stone(),i18n::tr(pending.wood()?"wood":"stone")):std::string(i18n::tr("Show planned site")));
      button({x+136,y,33,32},"x",[this,i]{command({Verb::CancelPlan,i});},false,"Remove this plan");
    }
  }
}
void Council::accounts(){
  auto& t=town();
  heading("Accounts",Mark::Laurel,692);
  label(192,"Available treasury",i18n::trf("{} coins",side().stock[3]),gold);
  int townHeld=t.heldCoins;
  for(auto& r:t.adults)if(r.visit.action==Allocation::Sell)townHeld+=r.visit.payment;
  label(222,"Promised payments",i18n::trf("{} coins   /   {} meals",townHeld,t.heldMeals));
  int purses=0,held=0;
  for(auto& f:t.families)purses+=f.coins;
  for(auto& supply:t.provisions(world()))held+=supply.held;
  label(252,"Private purses",i18n::trf("{} coins   /   {} held",purses,held),green);
  label(282,"Trade receipts",i18n::trf("{} coins   /   {} trips",side().earned,side().trips));
  divider(308);
  g.label(42,337,"RECENT ACTIVITY");
  int pages=std::max(1,(int(t.history.size())+6)/7);
  ledgerPage=std::clamp(ledgerPage,0,pages-1);
  for(int n=0;n<7;n++){
    int i=int(t.history.size())-1-n-ledgerPage*7;
    if(i<0)break;
    auto& h=t.history[i];
    float y=370+n*50.f;
    auto title=h.resident?residentName(h.resident):std::string(i18n::tr("Town"));
    const auto coinsText=h.coins?i18n::trf(h.coins==1?"{} coin":"{} coins",h.coins):std::string{};
    auto activity=i18n::tr(h.reason==Entry::CivicDuty?(h.quantity?"Extra shift owed":"Extra shift served"):name(h.reason));
    g.text(42,y,fit(format("{}   /   {}",title,activity),338-g.length(coinsText,Font::Bold)),cream,Font::Bold);
    if(h.coins)g.text(390,y,coinsText,gold,Font::Bold,Aln::Right);
    std::string detail=h.family?i18n::trf("House {}",h.family):std::string(i18n::tr("Town"));
    if(h.otherFamily)detail+=" "+i18n::trf("to {}",h.otherFamily);
    if(h.ticket)detail+=format("   #{}",h.ticket);
    // Errand progress can be seconds, work ticks, health or goods. Its
    // bonus is a coin movement, never a second inventory transaction.
    const bool payment=h.reason==Entry::PostedPay||h.reason==Entry::ReturnedPay||h.reason==Entry::BonusPaid||
                       h.reason==Entry::TreasuryTax||h.reason==Entry::CivicFine||h.reason==Entry::CivicReward||
                       h.reason==Entry::CivicDuty;
    if(h.quantity&&!payment){
      auto action=h.reason==Entry::Built||h.reason==Entry::Repaired;
      if(action)detail+="   "+i18n::trf("{:.1f}s on site",h.quantity*tickSeconds);
      else if(h.reason!=Entry::Wages)detail+=format("   {} {}",h.quantity,i18n::tr(name(h.good)));
    }
    const auto ago=i18n::trf("{}s ago",(world().tick-h.tick)/tickRate);
    g.text(42,y+20,fit(detail,338-g.length(ago,Font::Tiny),Font::Tiny),muted,Font::Tiny);
    g.text(390,y+20,ago,dim,Font::Tiny,Aln::Right);
    if(h.resident&&world().valid(h.resident))
      hit({42,y-11,350,44},[this,id=h.resident]{pick(id);},"Inspect this resident");
  }
  button({42,730,102,36},"Newer",[this]{--ledgerPage;},false,{},ledgerPage>0);
  button({289,730,102,36},"Older",[this]{++ledgerPage;},false,{},ledgerPage<pages-1);
  g.text(216,748,i18n::trf("{} of {}",ledgerPage+1,pages),muted,Font::Body,Aln::Middle);
}
} // namespace battle::rts
