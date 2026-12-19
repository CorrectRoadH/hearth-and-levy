#include "town/layout.hpp"
#include "town/view.hpp"
#include "rts/homes.hpp"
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
      if(w.canPlace(0,kind,plot.p,plot.generous))return plot.p;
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
  check(distance(extra,market)>8.f&&benefit>9.f,"outer ward not served by the second market");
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
        if(!u.active()||u.kind!=Worker||u.owner<0)continue;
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
  returningTree();
  if(argc>1&&std::string_view(argv[1])=="--growth"){
    const auto seed=argc>2?uint32_t(std::strtoul(argv[2],nullptr,10)):2187u;
    const int days=argc>3?std::clamp(std::atoi(argv[3]),1,120):12;
    growth(Map::Plains,seed,days);
    growth(Map::Frontier,seed,days);
    return 0;
  }
  growth(Map::Plains,2187,1);
  int samples=argc>1?std::clamp(std::atoi(argv[1]),1,2500):4;
  for(auto map:{Map::Plains,Map::Ridge,Map::Crossroads,Map::Frontier})
    for(int seats:{2,3,4})
      for(int i=0;i<samples;++i)layout(map,seats,i==0?913u:i==1?550758906u:battle::hash(i));
  std::printf("Validated %d settlement layouts.\n",12*samples);
  return 0;
} catch(const std::exception& e) {
  std::fprintf(stderr,"Landscape failed. %s\n",e.what());
  return 1;
}
