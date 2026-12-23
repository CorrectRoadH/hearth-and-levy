#include "council.hpp"
#include "rts/hydrology.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
// Match the dyes of the cloth.
constexpr Colour usualSides[]{0x8bcafa,0xf48562,0x65daa1,0xebaf54,0xd69cbe,0xce6d9e,0xbd84db,0xed777b};
constexpr Colour distinctSides[]{0x58b2f2,0xf58b45,0xf5e768,0xe79cc9,0x9fdcfb,0xf0b233,0x35c795,0xd5d9dc};
static_assert(std::size(usualSides)==owners&&std::size(distinctSides)==owners);
Box miniMap(const Canvas& g){return {g.width-237,g.height-237,207,207};}
// Only immutable geography is public in the dark. The chart stores no
// settlements, traffic, ships or deposits belonging to another faction.
const uint8_t* tidalChart(const Settings& settings){
  if(settings.map!=Map::Estuary)return nullptr;
  static const auto tiles=[&]{
    std::vector<uint8_t> data(Vision::side*Vision::side);
    for(int i=0;i<int(data.size());++i){
      const Point p{2*(i%Vision::side)+1-edge,2*(i/Vision::side)+1-edge};
      float bank=bankDistance(settings,p);
      data[i]=onBridge(settings,p)?4:bank<-9?3:bank<0?2:bank<bankWidth(p)?1:0;
    }
    return data;
  }();
  return tiles.data();
}
constexpr Colour terrainInk[][3]{
  {0x0c1d22,0x34473d,0x64694c}, // dry ground
  {0x182c2a,0x6b6652,0xb99d67}, // beach
  {0x0a2b36,0x195260,0x358693}, // shallows
  {0x091925,0x123448,0x18566d}, // open water
  {0x3a392f,0x89704c,0xd7ae75}  // bridge
};
}
std::optional<Point> Council::expeditionCentre() const {
  if(!town().war.active())return {};
  Point sum{};
  int count=0;
  for(const auto& r:town().adults){
    if(r.post.duty!=Duty::Expedition||!world().valid(r.id))continue;
    const auto& soldier=world().objects[r.id];
    if(!soldier.active())continue;
    sum=sum+soldier.p;
    ++count;
  }
  if(!count)return {};
  return sum*(1.f/count);
}
Colour Council::sideColour(int owner)const{
  return owner<0||owner>=owners?muted:(prefs.distinct?distinctSides:usualSides)[owner];
}
void Council::mapView(){
  const auto& w=world();
  const auto& sight=w.sight[session.local];
  const Point camera{float(screen.cam.target[0]),float(screen.cam.target[2])};
  map=miniMap(g);
  if(!mapDrag)chart.track(camera);
  panel({map.x-10,map.y-43,map.w+20,map.h+53});
  constexpr std::string_view modes[]{"Local","Region","World"};
  for(int i=0;i<3;i++){
    button({map.x+70*i,map.y-34,67,27},modes[i],[this,i]{
      chart.zoom(i,{float(screen.cam.target[0]),float(screen.cam.target[2])});
    },chart.level==i,format("Show {:.0f} m   /   Scroll the map to change scale",Overview::spans[i]));
  }
  g.rect(map,0x0c1d22);
  auto point=[&](Point p){return chart.project(map,p);};
  const float scale=map.w/chart.span(),cell=scale*2.f;
  auto corner=point({-edge,-edge});
  auto start=[&](float first,float off){return std::max(0,int(std::floor((first-off)/cell)));};
  const int x0=start(map.x,corner.x),y0=start(map.y,corner.z);
  const int x1=std::min(Vision::side,x0+int(chart.span()*.5f)+2);
  const int y1=std::min(Vision::side,y0+int(chart.span()*.5f)+2);
  const auto* terrain=tidalChart(w.config);
  // Only read the rows in this view. Merge runs of the same sight value.
  for(int row=y0;row<y1;++row){
    float top=std::max(map.y,corner.z+row*cell);
    float bottom=std::min(map.y+map.h,corner.z+(row+1)*cell+.2f);
    if(top>=bottom)continue;
    for(int x=x0;x<x1;){
      int base=row*Vision::side;
      auto v=sight.tiles[x+base];
      const int land=terrain?terrain[x+base]:0;
      int end=x+1;
      while(end<x1&&sight.tiles[end+base]==v&&(!terrain||terrain[end+base]==land))++end;
      if(v||land){
        float first=std::max(map.x,corner.x+x*cell);
        float last=std::min(map.x+map.w,corner.x+end*cell);
        if(last>first)g.rect({first,top,last-first,bottom-top},terrainInk[land][v]);
      }
      x=end;
    }
  }
  for(int i=1;i<4;++i){
    float d=map.w*i*.25f;
    g.line({map.x+d,map.y},{map.x+d,map.y+map.h},muted,.082f);
    g.line({map.x,map.y+d},{map.x+map.w,map.y+d},muted,.082f);
  }
  if(chart.level<2)for(int id:w.structures){
    const auto& o=w.objects[id];
    if(!o.alive()||o.owner!=session.local)continue;
    for(size_t i=1;i<o.street.size();++i){
      auto a=point(o.street[i-1]),b=point(o.street[i]);
      if(Overview::clip(map.inset(1),a,b))g.line(a,b,0xe8c994,.67f,chart.level==0?2.6f:1.45f);
    }
  }
  auto plotItem=[&](int id){
    const auto& o=w.objects[id];
    if(!o.active()||(o.owner!=session.local&&sight.at(o.p)!=2))return;
    auto p=point(o.p);
    if(!map.has(p))return;
    if(o.owner<0){
      Colour c=o.kind==Kind::Tree?0x274e37:o.kind==Kind::Ore?0xe99e55:o.kind==Kind::Berries?0xbad574:0xc6bca9;
      if(o.kind==Kind::Post)g.mark(Mark::Coin,p,11,gold);
      else g.disc(p,o.kind==Kind::Tree?std::clamp(1.2f*scale,1.35f,3.f):2.25f,c,1,false);
    }else if(building(o.kind)){
      const float radius=std::clamp(o.radius()*scale,1.5f,6.5f);
      const auto colour=sideColour(o.owner);
      if(o.kind==Kind::Town){
        g.disc(p,8,dark,1,false);
        g.mark(Mark::Castle,p,14,colour);
      }else{
        g.rect({p.x-radius-.5f,p.z-radius-.5f,radius*2+1,radius*2+1},dark,.8f);
        g.rect({p.x-radius,p.z-radius,radius*2,radius*2},o.kind==Kind::Farm?0xd2a354:colour,o.complete()?1.f:.57f);
      }
    }else{
      if(o.owner==session.local&&chart.level==0&&std::ranges::find(selected,id)!=selected.end())
        g.disc(p,3.5f,cream,1,false);
      g.disc(p,o.armedThreat()?2.05f:1.28f,sideColour(o.owner),1,false);
    }
  };
  for(int id:w.sources)plotItem(id);
  for(int id:w.structures)plotItem(id);
  for(int id:w.actors)plotItem(id);
  for(auto& boat:w.boats){
    if(boat.stage==Sailing::Fitting||(boat.owner!=session.local&&sight.at(boat.p)!=2))continue;
    auto pos=point(boat.p);
    if(!map.has(pos))continue;
    g.disc(pos,6,dark,.94f,false);
    g.mark(Mark::Triangle,pos,10,sideColour(boat.owner));
  }
  auto pin=[&](Point target){return Overview::pin(map,point(target),12);};
  if((page==Page::Relations||page==Page::Orders)&&town().survey.returned){
    auto p=pin(town().survey.point);
    g.disc(p,9,dark,.88f,false);
    g.mark(Mark::Eye,p,14,gold);
  }
  if(town().errand.active()||page==Page::Town){
    if(auto target=errandTarget()){
      auto p=pin(*target);
      g.disc(p,9,dark,.93f,false);
      g.mark(Mark::Diamond,p,16,green);
    }
  }
  if(side().rallied){
    auto p=pin(side().rally);
    g.disc(p,8,dark,.88f,false);
    g.mark(Mark::Flag,p,13,cream);
  }
  const auto& war=town().war;
  if(war.declared()||war.stage==WarStage::Collect||(page==Page::War&&war.rival>=0&&(war.stage==WarStage::Petition||war.stage==WarStage::Scout))){
    // The objective is a remembered location. Never follow a hidden rival.
    auto p=pin(war.objective);
    g.ring(p,10,10,gold);
    g.mark(Mark::Flag,p+Point{0,-8},17,gold);
  }
  if(auto party=expeditionCentre()){
    auto p=pin(*party);
    g.disc(p,11,dark,.91f,false);
    g.mark(war.stage==WarStage::Scout?Mark::Eye:envoysOut()?Mark::Laurel:Mark::Helmet,p,17,cream);
  }
  if(town().watch.alert(w.tick)){
    auto p=pin(town().watch.lastSeen);
    g.ring(p,10,10,red,.91f);
    g.mark(Mark::Swords,p,16,red);
  }
  auto onMap=[&](Point p){return point(ground(p));};
  Point corners[]{onMap({0,0}),onMap({g.width,0}),onMap({g.width,g.height}),onMap({0,g.height})};
  for(int i=0;i<4;i++){
    auto a=corners[i],b=corners[(i+1)%4];
    if(Overview::clip(map,a,b))g.line(a,b,cream,.9f,1.25f);
  }
  float length=chart.level==0?10.f:chart.level==1?25.f:50.f;
  auto a=Point{map.x+9,map.y+map.h-10};
  g.line(a,a+Point{length*scale,0},cream,.84f,2);
  g.text(a.x+length*scale+6,a.z-1,format("{:.0f} m",length),cream,Font::Tiny);
  g.text(map.x+map.w-12,map.y+13,"N",cream,Font::Tiny,Aln::Middle);
  g.border(map,brass,.7f);
}
void Council::markers(){
  const auto& w=world();
  const auto mapPanel=miniMap(g).inset(-10);
  const float factor=g.height/screen.cam.view_height;
  if(Community::hour(w.tick)<6||Community::hour(w.tick)>20)
    g.rect({0,0,g.width,g.height},0x102445,.23f);
  for(auto id:w.structures){
    auto& o=w.objects[id];
    if(!o.alive()||o.owner!=session.local||o.complete())continue;
    if((quick&&id==site)||(barrier(o.kind)&&id!=hovered))continue;
    auto p=project(o.p,pickHeight(o)+.42f);
    if(p.x<58||p.z<15||p.x>g.width-58||p.z>g.height-16)continue;
    if(p.x+58>mapPanel.x&&p.z+16>mapPanel.y)continue;
    Box b{p.x-58,p.z-14,116,31};
    g.rect(b,dark,.86f);
    g.text(p.x,p.z-1,objectName(o.kind),cream,Font::Tiny,Aln::Middle);
    g.rect({p.x-52,p.z+10,104,3},blue);
    g.rect({p.x-52,p.z+10,104*o.progress(),3},gold);
  }
  auto ring=[&](Point p,float radius,Colour colour){
    g.ring(project(p,.04f),radius*factor,radius*factor*.577f,colour,.86f);
  };
  // Draw only the visible front of a ground marker. A full screen-space
  // ellipse cuts across the walls behind the roof in an orthographic view.
  auto frontage=[&](const Object& o,Colour tint,bool active){
    const float scale=screen.cam.heading*pi*.25f;
    const Point forward{std::sin(scale),std::cos(scale)};
    const Point across{forward.z,-forward.x};
    const float radius=o.radius()+(building(o.kind)?.38f:.14f);
    if(active&&o.owner==session.local&&!o.street.empty()){
      // Trace the real path to the street. Don't draw lines under the house.
      auto prev=project(o.street.front(),.07f);
      for(size_t i=1;i<o.street.size();++i){
        const auto next=project(o.street[i],.07f);
        g.line(prev,next,dark,.58f,3.6f);
        g.line(prev,next,tint,.94f,1.55f);
        prev=next;
      }
      g.mark(Mark::Diamond,prev,11,tint);
    }
    if(fortification(o.kind)){
      const Point along{std::cos(o.angle),-std::sin(o.angle)};
      const Point normal{std::sin(o.angle),std::cos(o.angle)};
      Point base=o.p+normal*(dot(normal,forward)>=0?.61f:-.61f);
      Point a=project(base-along*o.radius(),.05f);
      Point b=project(base+along*o.radius(),.05f);
      g.line(a,b,dark,.73f,4);
      g.line(a,b,tint,.95f,2);
      g.disc(a,2.5f,tint,1,false);g.disc(b,2.5f,tint,1,false);
      return;
    }
    const float span=active?1.25f:.89f;
    auto at=[&](float t){
      return project(o.p+(across*std::sin(t)+forward*std::cos(t))*radius,.06f);
    };
    const int pieces=std::clamp(int(radius*factor*.18f),9,42);
    Point a=at(-span);
    if(active)g.disc(a,2.5f,tint,1,false);
    for(int i=1;i<=pieces;++i){
      Point b=at(-span+2*span*i/pieces);
      g.line(a,b,dark,.58f,active?4.f:3.f);
      g.line(a,b,tint,active?.94f:.72f,active?2.1f:1.4f);
      a=b;
    }
    if(active)g.disc(a,2.5f,tint,1,false);
  };
  if(page==Page::Town||town().errand.active()){
    if(auto target=errandTarget()){
      float radius=1.f,height=1.2f;
      const auto& request=town().errand;
      if(w.valid(request.site)){
        const auto& goal=w.objects[request.site];
        if(building(goal.kind)){
          radius=goal.radius()+.55f;
          // Leave enough room over the progress label at maximum zoom-out.
          height=goal.radius()+.84f+(goal.complete()?0.f:40.f/factor);
        }else if(goal.kind==Kind::Trader)height=2.3f;
      }
      ring(*target,radius,green);
      g.mark(Mark::Diamond,project(*target,height),21,green);
    }
  }
  const auto& war=town().war;
  if(page==Page::War&&war.rival>=0&&war.stage>=WarStage::Petition&&war.stage<=WarStage::Collect){
    float radius=spec(war.site).radius;
    ring(war.objective,radius+.6f,gold);
    g.mark(Mark::Flag,project(war.objective,radius+1.6f),29,gold);
  }
  if(page==Page::Watch&&w.valid(town().watch.focus)){
    auto& post=w.objects[town().watch.focus];
    ring(post.p,post.radius()+.6f,gold);
    g.mark(Mark::Shield,project(post.p,post.radius()+1.6f),29,gold);
  }
  for(auto& pending:town().plans){
    if(barrier(pending.kind)){
      auto a=project(pending.site,.22f);
      for(int i=0;i<pending.sections;++i){
        auto b=project(pending.at(i),.22f);
        if(i)g.line(a,b,brass,.8f,3.f);
        g.disc(b,3.f,gold,1,false);a=b;
      }
    }else ring(pending.site,spec(pending.kind).radius,brass);
    g.mark(Mark::Flag,project(pending.site,1.08f),22,gold);
  }
  if(side().rallied){
    const auto foot=project(side().rally,.02f),top=project(side().rally,1.52f);
    const bool lively=page==Page::Orders||page==Page::Watch||manoeuvre==Verb::Rally;
    ring(side().rally,.62f,lively?gold:brass);
    g.line(foot,top,dark,.9f,5);
    g.line(foot,top,cream,.96f,2);
    g.disc(top+Point{9,-1},14,dark,.78f,false);
    g.mark(Mark::Flag,top+Point{9,-1},19,lively?gold:cream);
  }
  if(plan!=Kind::Count&&mouse.x>(page==Page::None?0:427)&&mouse.z>82&&mouse.z<g.height-94&&!mapPanel.has(mouse)){
    auto p=ground(mouse);
    if(plan==Kind::Wharf)p=wharfSite(w,session.local,p).value_or(p);
    if(barrier(plan)){
      auto path=town().wallLine(w,session.local,drag?planStart:p,p,plan);
      bool valid=path.sections>0&&path.sections<=Proposal::maximum;
      bool funded=side().stock[2]>=path.stone()&&side().stock[1]>=path.wood();
      for(int i=0;i<std::min(path.sections,Proposal::maximum);++i){
        Point at=path.at(i);
        bool clear=w.canPlace(session.local,plan,at)&&!town().reserved(plan,at);
        valid&=clear;
        auto tint=!clear?red:funded?green:queue?gold:red;
        auto a=project(at-path.along*.91f,.23f),b=project(at+path.along*.91f,.23f);
        g.line(a,b,dark,.89f,9);
        g.line(a,b,tint,.93f,5);
        g.disc(a,3,cream,1,false);
        g.disc(b,3,cream,1,false);
      }
      auto text=path.sections>Proposal::maximum?std::string("Maximum 16 sections"):
        format("{} {}    /    {} {}{}",path.sections,path.sections==1?"section":"sections",path.wood()?path.wood():path.stone(),path.wood()?"wood":"stone",
               !valid?"    /    Blocked":!funded?(queue?"    /    Gather":"    /    Short"):"");
      float width=g.length(text,Font::Bold)+26;
      float x=std::clamp(mouse.x,14+width*.5f,g.width-14-width*.5f);
      float y=std::max(111.f,mouse.z-54.f);
      g.panel({x-width*.5f,y-16,width,32});
      g.text(x,y,text,valid&&(funded||queue)?gold:red,Font::Bold,Aln::Middle);
    }else{
      Proposal placed=plan==Kind::Gate?town().gateSite(w,session.local,p):Proposal{plan,p};
      p=placed.site;
      const bool clear=w.canPlace(session.local,plan,p)&&!town().reserved(plan,p);
      const auto cost=placed.cost();
      bool funded=true;
      for(int i=0;i<4;i++)if(cost[i]>side().stock[i])funded=false;
      const auto tint=clear?(funded?green:queue?gold:red):red;
      if(plan==Kind::Gate){
        const Point delta=placed.along*spec(plan).radius;
        const Point a=project(p-delta,.1f),b=project(p+delta,.1f);
        g.line(a,b,dark,.89f,7);g.line(a,b,tint,.93f,3);
        for(auto sign:{-1.f,1.f}){
          const auto base=project(p+delta*sign,.1f);
          const auto top=project(p+delta*sign,2.55f);
          g.line(base,top,dark,.86f,8);
          g.line(base,top,tint,.96f,4);
          g.disc(top,3,cream,.97f,false);
        }
        g.line(project(p-delta,2.55f),project(p+delta,2.55f),tint,.93f,2);
      }else ring(p,spec(plan).radius,tint);
      const auto statusText=clear?(funded?"":queue?"    Gather first":"    Short of supplies"):"    Blocked";
      const auto lineText=format("{}    {}{}",objectName(plan),price(cost),statusText);
      const float wide=g.length(lineText,Font::Bold)+28;
      const float left=std::clamp(mouse.x-wide*.5f,12.f,g.width-wide-12);
      const float y=std::max(110.f,mouse.z-std::min(148.f,46.f+factor*spec(plan).radius*.63f));
      g.panel({left,y-18,wide,36});
      g.text(left+14,y,lineText,tint,Font::Bold);
    }
  }
  for(int id:selected)if(w.valid(id)){
    auto& o=w.objects[id];
    if(!o.active())continue;
    auto p=project(o.prev+(o.p-o.prev)*session.alpha,2.29f);
    auto* r=town().find(id);
    if(!r)continue;
    auto& a=r->agreement;
    auto tint=a.personal()||a.client||(!a.active()&&r->visit.active())?green:gold;
    g.mark(Mark::Down,p,18,tint);
    if((o.load||r->post.spoils)&&selected.size()==1){
      auto detail=r->post.spoils?format("{} {}   /   Town stores",r->post.spoils,name(war.reason)):
        format("{} {}   /   {}",o.load,name(o.cargo),goodsOwner(*r));
      float wide=g.length(detail,Font::Tiny)+21;
      g.rect({p.x-wide*.5f,p.z-37,wide,26},dark,.89f);
      g.text(p.x,p.z-24,detail,tint,Font::Tiny,Aln::Middle);
    }
  }
  if(drag&&plan==Kind::Count&&manoeuvre==Verb::Go&&distance(mouse,down)>6){
    Box b{std::min(mouse.x,down.x),std::min(mouse.z,down.z),std::abs(mouse.x-down.x),std::abs(mouse.z-down.z)};
    g.rect(b,blue,.16f);g.border(b,gold);
  }
  if(plan==Kind::Count&&!drag&&w.valid(hovered)&&hovered!=site&&!mobile(w.objects[hovered].kind)){
    const auto& o=w.objects[hovered];
    if(o.complete()&&mouse.z>80&&mouse.z<g.height-98&&mouse.x>(page==Page::None?0:417)&&!mapPanel.has(mouse)){
      frontage(o,cream,false);
      if(hoverTime>.35f){
        const auto label=objectName(o.kind);
        const float wide=g.length(label,Font::Bold)+24;
        const float x=std::clamp(mouse.x,wide*.5f+10,g.width-wide*.5f-10);
        const float y=std::max(101.f,mouse.z-34);
        g.panel({x-wide*.5f,y-15,wide,30});
        g.text(x,y,label,cream,Font::Bold,Aln::Middle);
      }
    }
  }
  if(w.valid(site)&&!mobile(w.objects[site].kind)){
    auto& o=w.objects[site];
    if(o.owner!=session.local&&w.sight[session.local].at(o.p)!=2){site=0;return;}
    frontage(o,gold,true);
  }
}
} // namespace battle::rts
