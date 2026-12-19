#include "town/layout.hpp"
#include "town/perimeter.hpp"
#include "town/view.hpp"
#include "rts/homes.hpp"
#include "rts/hydrology.hpp"
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <utility>
using namespace battle::rts;
using battle::Point;
using enum Kind;
namespace {
void check(bool result,const char* what) {
  if(!result)throw std::runtime_error(what);
}
void border() {
  static_assert(edge>=256);
  Navigation nav;
  Route path;
  const Point start{2-edge,edge-5}, end{edge-4,8-edge};
  check(nav.clear(start)&&nav.clear(end)&&nav.find(start,end,path),"path across the enlarged map");
  nav.obstacle(end,1.f);
  check(!nav.clear(end),"outer obstacle ignored");
  Vision view;
  view.reveal(start,4.f);
  check(view.at(start)==2&&view.at(end)==0&&view.at({-78,75})==0,"outer fog tile alias");
  wire::Writer out(wire::Message::Order);
  out.command({Verb::Go,0,0,end});
  wire::Reader in(out.data);
  check(in.command().p==end,"outer coordinate lost");
  in.finish();
}

void civilianRouting(){
  Navigation nav;
  const Point start{-14.5f,.5f},end{15.5f,.5f};
  const Point bendA{-9.5f,3.5f},bendB{10.5f,3.5f};
  nav.pave(start,bendA,1,0);
  nav.pave(bendA,bendB,1,0);
  nav.pave(bendB,end,1,0);
  Route local,foreign,direct;
  check(nav.find(start,end,local,0)&&local.corners.size()>1,"worker ignored nearby lane");
  check(std::ranges::any_of(local.corners,[](Point p){return p.z>2.4f;}),"cut across lane");
  check(nav.find(start,end,foreign,1)&&foreign.corners.size()==1,"hidden lane disclosed to rival");
  check(nav.find(start,end,direct)&&direct.corners.size()==1,"defender followed civilian detour");
  nav.rebuild();
  check(nav.find(start,end,local,0)&&local.corners.size()==1,"stale street after map rebuild");
}

void replica(){
  {
    Object branch;
    branch.owner=1;
    branch.kind=House;
    branch.p={3.f,.2f};
    branch.street={{5.f,.2f},{8.f,.2f}};
    Vision sight;
    sight.reveal({5,1},11);
    check(seenStreet(branch,sight,0),"fully scouted road omitted");
    sight.tiles[Vision::cell({6,-.1f})]=1;
    check(!seenStreet(branch,sight,0),"hidden verge disclosed traffic");
  }
  Settings options;
  World w(options,Community::found),viewer(options,[](World& guest){guest.managed=true;});
  Community host(w);
  TownView own;
  auto receive=[&]{
    auto packet=snapshot(w,host.view(0),0);
    wire::Reader in(packet.data);
    receiveView(in,viewer,own,0);
    return packet.data.size();
  };
  int ownHall=w.sides[0].base,foreignHall=w.sides[1].base;
  const auto& street=w.objects[foreignHall].street;
  check(street.size()>=3,"missing market approach");
  w.sight[0].reveal(w.objects[foreignHall].p,2.f);
  const auto initial=receive();
  auto initialHash=w.digest();
  w.objects[ownHall].traffic=37;
  w.objects[foreignHall].traffic=94;
  check(initialHash!=w.digest(),"replay ignored street use");
  check(initial==receive(),"traffic enlarged snapshot");
  check(viewer.objects[ownHall].street==w.objects[ownHall].street,"own streets lost on guest");
  check(viewer.objects[foreignHall].street.empty(),"partial view disclosed hidden lane");
  check(viewer.objects[ownHall].traffic==32,"guest should receive a visible grade only");
  check(!viewer.objects[foreignHall].traffic,"hidden traffic disclosed to guest");
  // A late cottage used to pass the radius test even while occupying
  // the last accessible step of a neighbour. Find a similarly tight
  // site in the actual opening, then check both placement previews.
  bool porch=false;
  for(int id:w.structures){
    auto& b=w.objects[id];
    if(b.owner!=0||b.street.empty())continue;
    auto lane=std::exchange(b.street,{});
    for(int i=0;i<48;++i){
      const float angle=2*battle::pi*i/48;
      Point p=b.p+Point{std::cos(angle),std::sin(angle)}*(b.radius()+spec(House).radius+.67f);
      if(!Navigation::coversLanding(p,spec(House).radius,lane.front())||!w.canPlace(0,House,p))continue;
      b.street=lane;
      check(!w.canPlace(0,House,p)&&!viewer.canPlace(0,House,p),"guest and host must protect occupied steps");
      porch=true;
      break;
    }
    b.street=std::move(lane);
    if(porch)break;
  }
  check(porch,"no porch examined");
  // Frontier 2187. Two later cottages boxed an occupied landing into
  // one clear cell. The first step turns sharply towards the street.
  {
    World infill(w.config,[](World& map){
      map.managed=true;
      map.spawn(House,0,{-106.228f,-58.081f});
    });
    auto& home=infill.objects[infill.structures.front()];
    infill.sight[0].reveal(home.p,14);
    const Point close{-101.21f,-57.06f};
    home.street.clear();
    check(infill.canPlace(0,House,close),"missing regression infill");
    home.street={{-103.398f,-58.523f},{-102.805f,-58.617f},{-103.594f,-63.648f}};
    check(!Navigation::coversLanding(close,spec(House).radius,home.street.front())&&
          !infill.canPlace(0,House,close),"infill surrounded an open doorstep");
  }
  w.sight[0].reveal(w.objects[foreignHall].p,11.f);
  receive();
  check(viewer.objects[foreignHall].street==street,"scouted street not reproduced");
  check(viewer.objects[foreignHall].traffic==32,"scouted wear missing");
  auto& ownRoad=w.objects[ownHall].street;
  const auto hashBefore=w.digest();
  ownRoad.back().x+=.25f;
  check(hashBefore!=w.digest(),"replay ignored changed street");
  const auto original=ownRoad;
  auto invalid=[&]{
    try{receive();}catch(const wire::Error&){return true;}
    return false;
  };
  ownRoad.back()={0,80};
  check(invalid(),"implausible street length accepted");
  ownRoad.assign(Object::streetLimit+1,original.front());
  check(invalid(),"oversized branch accepted");
}

void townPlan(){
  Settings config;
  config.seed=913;
  World w(config,Community::found);
  Community host(w);
  auto& side=w.sides[0];
  side.stock={300,1200,900,300};
  District d(side.capital);
  w.sight[0].reveal(d.centre,38);
  auto choose=[&](Kind kind,TownGoal goal=TownGoal::Auto){
    Leadership mayor;
    mayor.resident=goal==TownGoal::Auto?0:host.view(0).adults[0].id;
    mayor.current=goal;
    auto options=plots(w,0,kind,d.centre,mayor);
    for(auto plot:options)
      if(districtAllowed(w,0,kind,plot.p)&&w.canPlace(0,kind,plot.p,plot.generous))return plot.p;
    throw std::runtime_error("no room for founding district");
  };
  auto market=d.local(choose(Market));
  auto cottage=d.local(choose(House));
  auto farm=d.local(choose(Farm));
  check(distance(market,marketCorner)<1.5f&&cottage.x<-6&&farm.z<-6,"missing commercial, domestic or agricultural quarter");
  for(int id:w.structures){
    const auto& h=w.objects[id];
    if(h.owner==0&&residence(h.kind))
      check(distance(market,d.local(h.p))<8.5f,"first market too far from a founding home");
  }
  bool changed=false;
  for(Kind k:{Market,House,Weaver,Barracks,Pasture,Farm}){
    auto ordinary=choose(k);
    for(auto goal:{TownGoal::Trade,TownGoal::Defence,TownGoal::Housing,TownGoal::Food})
      changed|=choose(k,goal)!=ordinary;
  }
  check(changed,"leader's brief ignored in automatic land use");
  std::vector<std::pair<int,std::vector<Point>>> built;
  for(Kind k:{Market,Farm,House,House,Weaver,Barracks}){
    auto p=choose(k);
    auto q=d.local(p);
    check(q.x<0||q.x>27||std::abs(q.z)>spec(k).radius+1.5f,"approach blocked");
    check(host.request(0,{Verb::Project,int(k),0,p}).empty(),"funded site rejected");
    auto& b=w.objects[w.structures.back()];
    check(b.p==p&&b.street.empty(),"player plan overridden");
    auto before=w.nav.revision();
    w.rebuild();
    check(w.nav.revision()!=before&&b.street.size()>=2,"new site not joined to town");
    auto entrance=b.street.front();
    check(w.nav.clear(entrance)&&w.nav.follows(entrance,0),"unusable landing");
    if(k==Market||k==Farm||residence(k)){
      auto plot=address(w,b);
      check(!plot.street.empty(),"skipped a clear frontage");
      const auto direction=d.forward*plot.front.x+d.side*plot.front.z;
      check(dot(direction,{std::sin(b.angle),std::cos(b.angle)})>.99f,"wrong frontage angle");
    }
    if(residence(k)){
      auto door=homeDoor(b,config.slots[0].faction);
      const Point facing{std::sin(b.angle),std::cos(b.angle)};
      check(dot(entrance-door,facing)>1.f&&std::abs(dot(entrance-door,right(facing)))<1.f,
            "path missed actual front step");
    }
    for(auto& [id,lane]:built)
      check(w.objects[id].street==lane,"existing roads moved during construction");
    built.emplace_back(b.id,b.street);
  }

  for(int n=0;n<5;++n){
    auto p=choose(House);
    check(host.request(0,{Verb::Project,int(House),0,p}).empty(),"housing extension refused");
    w.rebuild();
  }
  auto extra=d.local(choose(Market,TownGoal::Trade));
  float benefit=0;
  for(int id:w.structures){
    const auto& h=w.objects[id];
    if(h.owner!=0||!residence(h.kind))continue;
    const auto p=d.local(h.p);
    benefit+=std::max(0.f,distance(p,market)-distance(p,extra));
  }
  if(distance(extra,market)<=8.f||benefit<=9.f)
    std::fprintf(stderr,"second market at %.1f,%.1f saves %.1f m\n",extra.x,extra.z,benefit);
  check(distance(extra,market)>8.f&&benefit>9.f,"outer ward not served by the second market");
}

void districtSurvey(Map map){
  Settings settings;
  settings.map=map;
  settings.seed=913;
  World w(settings,Community::found);
  auto& side=w.sides[0];
  const auto& ring=perimeter(settings);
  const District d(side.capital);
  const Point green=d.at(common[0].x,common[0].z);
  const Point outside=d.at(ring.entrance.site.x+5.f,0);
  auto before=curtainProgress(w,0);
  check(before.total>70&&!before.complete&&!before.funded&&!before.extension,"invalid founding perimeter");
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner||(!residence(b.kind)&&b.kind!=Market))continue;
    check(ring.clear(d.local(b.p),b.radius(),1.44f),"founding building crowds a gate approach");
  }
  side.population=108;
  auto after=curtainProgress(w,0);
  check(after.extension&&after.total>before.total+20,"town did not plan a second ward");
  check(!districtAllowed(w,0,House,outside)&&!districtAllowed(w,0,Market,outside),
        "civilian frontage planned beyond the approach");
  int sites=0;
  for(auto plot:parcels(House,settings.seed,map==Map::Frontier))
    if(ring.borough(plot.p)&&districtAllowed(w,0,House,d.at(plot.p.x,plot.p.z)))++sites;
  check(sites>=4,"no room in residential extension");
  std::vector<Proposal> route{ring.entrance};
  for(auto& wing:ring.wing)route.insert(route.end(),wing.begin(),wing.end());
  Navigation chart=w.nav;
  std::vector<Proposal> gates;
  for(size_t i=0;i<route.size();++i){
    const auto& lot=route[i];
    const auto piece=ring.place(d,lot);
    const float radius=spec(piece.kind).radius;
    for(size_t j=0;j<i;++j)
      check(distance(lot.site,route[j].site)>=radius+spec(route[j].kind).radius+siteGap(lot.kind,route[j].kind),
            "paid sections cannot join");
    for(auto& b:w.objects){
      if(!b.id||!b.alive()||mobile(b.kind))continue;
      check(distance(piece.site,b.p)>=radius+b.radius()+siteGap(piece.kind,b.kind),
            "founding structure or resource blocks projected curtain");
      if(residence(b.kind)||b.kind==Market){
        if(distance(piece.site,b.p)<radius+b.radius()+1.48f){
          const auto lotCentre=d.local(b.p);
          std::fprintf(stderr,"civilian %.2f %.2f beside %.2f %.2f\n",lotCentre.x,lotCentre.z,lot.site.x,lot.site.z);
        }
        check(distance(piece.site,b.p)>=radius+b.radius()+1.48f,"house or stall against curtain");
      }
    }
    check(!districtAllowed(w,0,House,piece.site)&&!districtAllowed(w,0,Market,piece.site),
          "living quarter intrudes on wall site");
    if(piece.kind==Gate)gates.push_back(piece);
    else chart.obstacle(piece.site,radius);
  }
  check(gates.size()==5,"expected main, two field and two residential gates");
  Route path;
  for(const auto& gate:gates){
    Point across=right(gate.along)*2.7f;
    check(chart.straight(gate.site-across,gate.site+across,Passage::Cart),"blocked gate approach");
    check(chart.find(green,gate.site,path,0,Passage::Cart),"cart cannot reach planned gate");
  }
  check(chart.find(green,outside,path,0),"town lost access to the road");
  for(auto& gate:gates)chart.obstacle(gate.site,spec(Gate).radius);
  check(!chart.find(green,outside,path,0),"closed perimeter leaves an infantry gap");
  check(chart.separated(outside,side.capital),"blocked building hid the need to breach a wall");
  check(w.nav.find(green,outside,path,0),"unbuilt wall changed physical access");
}

// A slower integration exercise. The town is given a treasury for a
// full building campaign, but each bay must be bought, staffed and built
// by ordinary residents. Then an enemy marches in from the trade road.
void curtain(Map map,uint32_t seed,int deadline){
  Settings settings;
  settings.seed=seed;
  settings.map=map;
  settings.limit=200;
  settings.slots[1].seat=Seat::Human;
  World w(settings,Community::found);
  Community host(w);
  auto& side=w.sides[0];
  const auto& ledger=host.view(0);
  side.stock={9000,9000,9000,9000};
  auto lead=[&](LeadershipOrder action,int value){
    Command order{Verb::Leadership,int(action),value};
    order.serial=ledger.leader.serial;
    check(host.request(0,order).empty(),"leadership order rejected");
  };
  lead(LeadershipOrder::Appoint,ledger.adults.front().id);
  lead(LeadershipOrder::Goal,int(TownGoal::Defence));
  lead(LeadershipOrder::Style,int(LeadershipStyle::Reward));
  check(host.request(0,{Verb::Pledge,int(Job::Build),3}).empty(),"builder incentive refused");
  auto progress=curtainProgress(w,0);
  int day=0;
  for(;day<deadline&&!w.finished()&&(!progress.extension||progress.complete<progress.total);++day){
    for(int tick=0;tick<Community::day;++tick)host.step();
    progress=curtainProgress(w,0);
  }
  std::printf("Map %d day %d. Finished %d of %d planned sections including %d gates.\n",
              int(map),day,progress.complete,progress.total,progress.gates);
  check(progress.extension&&progress.complete==progress.total&&progress.gates==5&&!progress.manual,
        "unfinished borough");
  const District district(side.capital);
  const auto& plan=perimeter(settings);
  const Point gate=plan.place(district,plan.entrance).site;
  const int door=w.nearest(0,gate,Gate);
  const auto green=w.objects[side.base].street.front();
  const Point enemy=gate+district.forward*7.5f;
  Route route;
  w.rebuild();
  check(door&&w.objects[door].gateOpen()&&w.nav.find(green,enemy,route,0,Passage::Cart),
        "commercial road sealed in peace");
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(b.owner||!b.alive()||(!residence(b.kind)&&b.kind!=Market))continue;
    if(!plan.clear(district.local(b.p),b.radius(),1.44f)){
      auto where=district.local(b.p);
      std::fprintf(stderr,"Plot %d kind %d at %.2f,%.2f radius %.2f.\n",
                   b.id,int(b.kind),where.x,where.z,b.radius());
      check(false,"grown neighbourhood crowded its curtain");
    }
    check(!b.street.empty()&&w.nav.find(green,b.street.front(),route,0),"lost a household on expansion");
  }
  auto occupied=[&](){
    return std::ranges::any_of(w.actors,[&](int id){
      auto& u=w.objects[id];
      return u.active()&&distance(u.p,gate)<3.f;
    });
  };
  for(int tick=0;tick<20*tickRate&&occupied();++tick)host.step();
  check(!occupied()&&w.enemy(0,1),"no clear moment for the siege");
  int ram=w.spawn(Ram,1,enemy);
  check(ram&&w.apply(1,{Verb::AttackMove,0,0,side.capital,{ram}}).empty(),"assault order refused");
  for(int tick=0;tick<3*tickRate&&w.objects[door].gate<Object::gateTicks;++tick)host.step();
  if(!ledger.watch.alert(w.tick)||w.objects[door].gate!=Object::gateTicks){
    std::fprintf(stderr,"At tick %d door %d swing %d occupied %d alert %d enemy %d.\n",
                 w.tick,door,w.objects[door].gate,int(occupied()),int(ledger.watch.alert(w.tick)),w.objects[ram].enemy);
    check(false,"approach gate stayed open under attack");
  }
  check(!w.nav.straight(gate+district.forward*2.f,gate-district.forward*2.f),
        "a route remained through a barred gate");
  // A traveller already between the leaves can briefly hold another
  // gate open. Watch the full approach, including a possible diversion
  // towards a second gate under covering fire.
  std::vector<std::pair<int,int>> barriers;
  for(int id:w.structures){
    const auto& b=w.objects[id];
    if(!b.owner&&b.alive()&&fortification(b.kind))barriers.emplace_back(id,b.hp);
  }
  int hit=0,elapsed=0;
  for(;elapsed<40*tickRate&&w.valid(ram)&&!hit;++elapsed){
    host.step();
    for(auto [id,hp]:barriers)if(w.objects[id].hp<hp){
      hit=id;
      break;
    }
  }
  check(!w.valid(ram)||hit,"ram neither intercepted nor engaging the curtain");
  std::printf("Siege after %.1f s. %s\n",float(elapsed)/tickRate,hit?
              (hit==door?"The ram struck the gate.":"The ram struck a wall or adjoining gate."):
              "Defenders destroyed the ram outside the gate.");
}

void coastline(){
  Settings s;
  check(bridges(s).empty()&&!mooring(s,{0,0})&&!navigableWater(s,{0,0})&&
        landPassage(s,{0,0}),"water on dry map");
  s.map=Map::Estuary;
  s.slots[1].seat=Seat::Human;
  s.slots[2].seat=Seat::Human;
  s.slots[3].seat=Seat::Human;
  World host(s,Community::found);
  check(bridges(s).size()>=3,"no alternate crossing");
  const Point ocean{0,226};
  check(waterDepth(s,ocean)>6&&!landPassage(s,ocean)&&!host.nav.clear(ocean),"walkable ocean");
  check(!host.nav.straight({-48,16},{48,16}),"walkable midstream");
  for(const auto& span:bridges(s)){
    auto middle=(span.a+span.b)*.5f;
    check(onBridge(s,middle)&&navigableWater(s,middle,1)&&landPassage(s,middle),
          "boats and army need different paths at a bridge");
    check(host.nav.straight(span.a,span.b,Passage::Cart),"blocked bridge");
    host.sight[0].reveal(middle,12);
    check(!host.canPlace(0,House,middle),"house on bridge");
  }
  check(!waterRoute(s,ocean,ocean,1).empty()&&waterRoute(s,ocean,host.sides[0].capital,1).empty(),
        "invalid maritime destination");
  check(!navigableWater(s,ocean,-1)&&!navigableWater(s,{NAN,0},1)&&
        !landPassage(s,{0,INFINITY})&&!berth(s,ocean,INFINITY),"invalid water query accepted");
  check(waterRoute(s,{2,29},{-10,68},1).size()>1,"skiff clipped the south bridge pier");
  for(int seat=0;seat<4;++seat){
    auto town=host.sides[seat].capital;
    const auto porch=host.objects[host.sides[seat].base].street.front();
    std::optional<Point> arrival;
    for(int z=-43;z<=43&&!arrival;++z)for(int x=-43;x<=43&&!arrival;++x){
      Point site=town+Point{float(x),float(z)};
      if(distance(town,site)>43||!host.nav.clear(site)||!landPassage(s,site,2.15f))continue;
      arrival=mooring(s,site,12);
    }
    check(arrival.has_value()&&navigableWater(s,*arrival,1),"no coastal access from a founding town");
    check(!mooring(s,town,12),"inland harbour");
    auto voyage=waterRoute(s,*arrival,ocean,1);
    check(!voyage.empty()&&voyage.back()==ocean,"route never reached open water");
    Point boat=*arrival;
    for(auto end:voyage){
      const int steps=1+int(distance(boat,end)*16.f);
      for(int n=1;n<=steps;++n)
        check(navigableWater(s,boat+(end-boat)*(float(n)/steps),1),"skiff crossed the bank");
      boat=end;
    }
    Route cart;
    const Point other=host.objects[host.sides[seat^1].base].street.front();
    check(host.nav.find(porch,other,cart,seat,Passage::Cart),"bridge route cut off a settlement");
    auto& cells=host.sight[seat].tiles;
    cells.fill(0);
    check(!wharfSite(host,seat,town,55.f),"undiscovered landing revealed");
    cells.fill(2);
    const auto site=wharfSite(host,seat,town,55.f);
    check(site&&host.canPlace(seat,Wharf,*site)&&distance(town,*site)<44.f,"no usable fishing wharf");
    const auto dock=berth(s,*site);
    check(dock&&waterDepth(s,dock->quay)>.15f&&dock->boat==*mooring(s,*site),"pontoon on the bank");
    Point dir{std::sin(dock->heading),std::cos(dock->heading)};
    check(distance(dock->quay+dir*3.4f,dock->boat)<.01f&&wharfSite(host,seat,*site)==site,
          "legal landing shifted or skiff faces ashore");
    cells.fill(1);
    check(!wharfSite(host,seat,*site),"remembered shoreline leaked occupancy");
    host.sight[seat].reveal(*site,12.f);
    check(wharfSite(host,seat,*site+dir*2.f).has_value(),"revealed shoreline failed to snap");
    const int id=host.spawn(Wharf,seat,*site);
    auto& wharf=host.objects[id];
    wharf.angle=streetFacing(host,wharf);
    host.rebuild();
    check(std::abs(wharf.angle-dock->heading)<.001f&&!wharf.street.empty()&&
          distance(wharf.street.front(),dock->quay)>distance(*site,dock->quay),
          "fishmonger's dry landing faces the river");
    check(!wharfSite(host,seat,*site),"wharf on an existing foundation");
  }
}

void layout(Map map,int seats,uint32_t seed){
  Settings config;
  config.map=map;
  config.seed=seed;
  for(int i=1;i<seats;i++)config.slots[i].seat=Seat::Human;
  if(seats==4&&(seed&1u)){
    config.slots[3].seat=Seat::Normal;
    config.slots[3].faction=Faction::Barbarian;
  }
  World w(config,Community::found);
  const auto roads=highways(config);
  int outer=0;
  for(int k:w.sources){
    const Object& source=w.objects[k];
    if(std::max(std::abs(source.p.x),std::abs(source.p.z))>edge*.79f)++outer;
    check(source.p==clampToMap(source.p,source.radius()),"resource off map");
    check(landPassage(config,source.p,source.radius())&&!onBridge(config,source.p),"underwater deposit");
    // The signed highway through a gate is protected even when the road
    // in front of the town turns sharply to cross a ridge.
    if(source.kind==Post){
      check(std::ranges::any_of(roads,[&](const Lane& lane){return lane.gap2(source.p)<sq(.11f);}),
            "trade post disconnected from public road");
    }else{
      bool close=false;
      for(int i=0;i<seats;++i)
        if(distance(w.sides[i].capital,source.p)<39.f)close=true;
      if(!close)for(const auto& lane:roads)
        check(lane.gap2(source.p)>=sq(lane.width+source.radius()),"road obstructed by deposit");
    }
  }
  check(outer>5,"empty expansion territory");
  for(int i=0;i<seats;i++){
    District d(w.sides[i].capital);
    auto streets=roads;
    float exit=map==Map::Frontier?30.f:22.f;
    check(w.nav.straight(d.at(11,0),d.at(exit,0),Passage::Cart),"cartway blocked across gate");
    for(int x=11;x<=int(exit);++x){
      auto p=d.at(float(x),0);
      check(std::ranges::any_of(roads,[&](const Lane& way){return way.gap2(p)<sq(.06f);}),
            "caravan route bent into the planned palisade");
    }
    float served=0;
    int households=0;
    for(int id:w.structures){
      const auto& site=w.objects[id];
      if(site.owner!=i||fortification(site.kind))continue;
      const auto& street=site.street;
      if(street.size()<2||street.size()>Object::streetLimit){
        std::fprintf(stderr,"map %d seed %u seat %d: missing lane at %d (%d)\n",
                     int(map),seed,i,id,int(site.kind));
        check(false,"invalid street");
      }
      for(auto p:street)
        check(w.nav.clear(p)&&w.nav.follows(p,i),"street not on a walkable navigation cell");
      if(site.kind==Town){
        check(street.size()==std::size(common)&&street.front()==street.back(),"missing path round common");
        // All three civic meshes, including the outer temple steps,
        // fit inside 4.41 m. Leave a whole cart between path and corner.
        for(size_t n=1;n<street.size();++n){
          Lane reach{street[n-1],street[n],streetWidth(Town)};
          check(reach.gap2(d.centre)>sq(4.41f+.54f),"keep intrudes on cartway");
        }
      }
      if(site.kind==Market){
        Route cart;
        check(w.nav.find(street.front(),d.at(18,0),cart,i,Passage::Cart),"market cut off from gate");
      }
      if(residence(site.kind)){
        const Point facing{std::sin(site.angle),std::cos(site.angle)};
        const Point door=homeDoor(site,config.slots[i].faction);
        check(dot(street.front()-door,facing)>.54f,"landing behind doorway");
        auto plot=address(w,site);
        check(!plot.street.empty()&&dot(facing,d.forward*plot.front.x+d.side*plot.front.z)>.99f,
              "house did not face its street");
        if(map==Map::Frontier){
          int stall=w.nearest(i,site.p,Market);
          check(stall>0&&distance(w.objects[stall].p,site.p)<25.f,"remote Frontier household");
          served+=distance(w.objects[stall].p,site.p);
          ++households;
        }
      }
      const auto junction=site.kind==Town?street.front():street.back();
      check(std::ranges::any_of(streets,[&](const Lane& lane){return lane.gap2(junction)<sq(.12f);}),
            "branch disconnected from established street");
      for(size_t n=1;n<street.size();++n)
        streets.push_back({street[n-1],street[n],streetWidth(site.kind)});
    }
    if(map!=Map::Frontier){
      for(Kind kind:{Tree,Berries,Rock,Ore}){
        int id=w.nearest(-1,d.centre,kind);
        check(id&&distance(d.centre,w.objects[id].p)<14.f,"starting supplies too far");
      }
      for(int x=15;x<=23;++x)for(int z=-10;z<=10;++z){
        if(w.nav.clear(d.at(float(x),float(z))))continue;
        std::fprintf(stderr,"map %d seed %u seat %d: (%d,%d)\n",int(map),seed,i,x,z);
        check(false,"no room for palisade");
      }
    }else{
      check(households==32&&served/households<14.f,"markets clustered away from the homes");
      int mine=w.nearest(i,d.centre,Depot), seams=0,trees=0;
      for(int id:w.structures){
        const auto& field=w.objects[id];
        if(field.kind!=Farm||field.owner!=i)continue;
        for(const auto& lane:streets)
          check(lane.gap2(field.p)>sq(1.81f),"cart track laid across a field");
      }
      for(int k:w.sources){
        const auto& o=w.objects[k];
        if(o.kind==Ore&&distance(o.p,w.objects[mine].p)<9)++seams;
        if(o.kind==Tree&&distance(o.p,d.centre)<39.f)++trees;
      }
      check(seams==2,"outside mine radius");
      check(trees==(w.sides[i].stock[1]>200?30:5),"woodland supply changed by house placement");
    }
    int adults=0;
    for(int k:w.actors){
      const auto& u=w.objects[k];
      if(u.owner!=i)continue;
      ++adults;
      check(w.nav.clear(u.p),"founder on blocked square");
      Route route;
      check(w.nav.find(u.p,d.centre,route),"founder isolated from green");
    }
    check(adults==(map==Map::Frontier?64:8),"founding population");
    for(const auto& a:w.objects)if(a.id&&distance(a.p,d.centre)<38){
      for(int k=a.id+1;k<int(w.objects.size());++k){
        const auto& b=w.objects[k];
        if((b.p-a.p).sq()<sq(a.radius()+b.radius())){
          std::fprintf(stderr,"map %d seed %u seat %d: %d %d (%.3f %.3f) vs %d %d (%.3f %.3f)\n",
            int(map),seed,i,a.id,int(a.kind),a.p.x,a.p.z,b.id,int(b.kind),b.p.x,b.p.z);
          check(false,"overlapping founding objects");
        }
      }
    }
  }
}

void returningTree(){
  Settings options;
  options.map=Map::Frontier;
  World w(options,Community::found);
  District d(w.sides[0].capital);
  auto p=d.at(-32.75f,-1.12f);
  auto& tree=w.objects[w.spawn(Tree,-1,p+Point{.32f,3.94f})];
  tree.hp=0;
  tree.amount=0;
  tree.killed=0;
  auto& farm=w.objects[w.spawn(Farm,0,p,false)];
  farm.angle=0;
  w.rebuild();
  check(farm.street.size()>=2,"coppice prevented a viable farm entrance");
  // Advance the obstacle map to the next timber rotation. The porch
  // should still be clear even when a resident has taken that tree.
  Navigation mature=w.nav;
  mature.obstacle(tree.p,.39f);
  for(size_t i=1;i<farm.street.size();++i)
    check(mature.straight(farm.street[i-1],farm.street[i]),"tree grew through farm approach");
}

void growth(Map map,uint32_t seed,int days){
  Settings config;
  config.map=map;
  config.seed=seed;
  config.limit=200;
  const int count=map==Map::Frontier?4:2;
  for(int i=0;i<count;++i){
    config.slots[i].seat=Seat::Human;
    config.slots[i].team=i%2;
  }
  World w(config,Community::found),guest(config,[](World& g){g.managed=true;});
  Community host(w);
  std::array<double,players> travelled{},onRoad{};
  size_t largest=0;
  int peak=0,checked=0;
  for(int day=1;day<=days;++day){
    for(int tick=0;tick<Community::day;++tick){
      host.step();
      for(int id:w.actors){
        const auto& u=w.objects[id];
        if(!u.active()||u.kind!=Worker||u.owner<0||u.owner>=players)continue;
        auto metres=distance(u.p,u.prev);
        if(metres<.018f||metres>.48f)continue;
        travelled[u.owner]+=metres;
        if(w.nav.follows(u.p,u.owner))onRoad[u.owner]+=metres;
      }
    }
    // A council project authorised on the final tick of a day joins
    // the street network in the next navigation rebuild.
    w.rebuild();
    int population=0;
    for(int seat=0;seat<count;++seat){
      population+=w.sides[seat].population;
      auto packet=snapshot(w,host.view(seat),seat);
      largest=std::max(largest,packet.data.size());
      TownView ledger;
      wire::Reader in(packet.data);
      receiveView(in,guest,ledger,seat);
      int sites=0,used=0,worn=0,blocked=0;
      float longest=0,total=0;
      int homes=0;
      const auto& hall=w.objects[w.sides[seat].base];
      check(!hall.street.empty(),"no road through the green");
      for(int id:w.structures){
        const auto& b=w.objects[id];
        if(!b.alive()||b.owner!=seat||fortification(b.kind))continue;
        const auto& shown=guest.objects[id];
        check(shown.street==b.street&&shown.traffic==trafficBands[wearGrade(b)],"guest road mismatch");
        ++sites;
        used+=wearGrade(b)>0;
        worn+=wearGrade(b)==3;
        Route walk;
        if(b.street.size()<2||!w.nav.clear(b.street.front())||
           !w.nav.find(b.street.front(),hall.street.front(),walk,seat)){
          std::fprintf(stderr,"map %d seed %u seat %d day %d: blocked %d (%d) at %.2f %.2f\n",
                       int(map),seed,seat,day,id,int(b.kind),b.p.x,b.p.z);
          ++blocked;
        }
        if(residence(b.kind)){
          int shop=w.nearest(seat,b.p,Market);
          if(shop){
            float gap=distance(b.p,w.objects[shop].p);
            longest=std::max(longest,gap);
            total+=gap;
            ++homes;
          }
        }
      }
      check(!blocked,"building isolated by town growth");
      checked+=sites;
      check(used>0&&onRoad[seat]>0,"no wear despite pedestrian activity");
      if(day==days){
        std::printf("map %d seed %u seat %d day %d: sites %d worn %d heavy %d road %.1f%% homes %d market avg %.1fm max %.1fm\n",
                    int(map),seed,seat,day,sites,used,worn,100*onRoad[seat]/travelled[seat],homes,total/std::max(1,homes),longest);
        if(days>=12)check(worn>0,"busy town never wore in a road");
      }
    }
    peak=std::max(peak,population);
  }
  std::printf("Peak population %d. Checked %d approaches. Maximum snapshot %zu bytes.\n",peak,checked,largest);
}
} // namespace
int main(int argc,char** argv) try {
  border();
  civilianRouting();
  replica();
  townPlan();
  districtSurvey(Map::Plains);
  districtSurvey(Map::Frontier);
  districtSurvey(Map::Estuary);
  coastline();
  returningTree();
  if(argc>1&&std::string_view(argv[1])=="--curtain"){
    curtain(Map::Plains,2187,45);
    curtain(Map::Frontier,913,54);
    return 0;
  }
  if(argc>1&&std::string_view(argv[1])=="--growth"){
    const auto seed=argc>2?uint32_t(std::strtoul(argv[2],nullptr,10)):2187u;
    const int days=argc>3?std::clamp(std::atoi(argv[3]),1,120):12;
    growth(Map::Plains,seed,days);
    growth(Map::Frontier,seed,days);
    return 0;
  }
  growth(Map::Plains,2187,1);
  int samples=argc>1?std::clamp(std::atoi(argv[1]),1,2500):4;
  for(auto map:{Map::Plains,Map::Ridge,Map::Crossroads,Map::Frontier,Map::Estuary})
    for(int seats:{2,3,4})
      for(int i=0;i<samples;++i)layout(map,seats,i==0?913u:i==1?550758906u:battle::hash(i));
  std::printf("Validated %d settlement layouts.\n",15*samples);
  return 0;
} catch(const std::exception& e) {
  std::fprintf(stderr,"Landscape failed. %s\n",e.what());
  return 1;
}
