#include "council.hpp"

namespace battle::rts {
using namespace ink;
using std::format;
namespace {
constexpr Colour sides[]{0x8bcafa,0xf48562,0x65daa1,0xebaf54};
Box miniMap(const Canvas& g){return {g.width-237,g.height-237,207,207};}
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
void Council::mapView(){
  auto& w=world();
  map=miniMap(g);
  panel(map.inset(-10));
  g.rect(map,0x0a161b);
  auto& sight=w.sight[session.local];
  auto point=[&](Point p){
    return Point{map.x+map.w*(p.x+edge)/(2*edge),map.y+map.h*(p.z+edge)/(2*edge)};
  };
  // Horizontal runs keep the map's sprite cost proportional to the frontier.
  float cell=map.w/Vision::side;
  for(int row=0;row<Vision::side;row++){
    for(int x=0;x<Vision::side;){
      auto v=sight.tiles[x+row*Vision::side];
      int end=x+1;
      while(end<Vision::side&&sight.tiles[end+row*Vision::side]==v)++end;
      if(v)g.rect({map.x+x*cell,map.y+row*cell,(end-x)*cell,cell+.18f},v==2?0x626449:0x303f39);
      x=end;
    }
  }
  auto plotItem=[&](int id){
    auto& o=w.objects[id];
    if(!o.active()||(o.owner!=session.local&&sight.at(o.p)!=2))return;
    auto p=point(o.p);
    if(o.owner<0){
      Colour c=o.kind==Kind::Tree?0x27523f:o.kind==Kind::Ore?0xd99951:o.kind==Kind::Berries?0xb2bf68:0xb7bcab;
      if(o.kind==Kind::Post)g.mark(Mark::Coin,p,9,gold);
      else g.disc(p,o.kind==Kind::Tree?2.1f:2.5f,c,1,false);
    }else if(building(o.kind)){
      float radius=o.kind==Kind::Town?5.f:2.6f;
      g.rect({p.x-radius,p.z-radius,radius*2,radius*2},sides[o.owner]);
    }else g.disc(p,2.f,sides[o.owner],1,false);
  };
  for(int id:w.sources)plotItem(id);
  for(int id:w.structures)plotItem(id);
  for(int id:w.actors)plotItem(id);
  if(town().errand.active()||page==Page::Town){
    if(auto target=errandTarget()){
      auto p=point(*target);
      g.disc(p,9,dark,.93f,false);
      g.mark(Mark::Diamond,p,16,green);
    }
  }
  const auto& war=town().war;
  if(war.declared()||war.stage==WarStage::Collect||(page==Page::War&&war.rival>=0&&(war.stage==WarStage::Petition||war.stage==WarStage::Scout))){
    // The objective is a remembered location. Never follow a hidden rival.
    auto p=point(war.objective);
    g.ring(p,10,10,gold);
    g.mark(Mark::Flag,p+Point{0,-8},17,gold);
  }
  if(auto party=expeditionCentre()){
    auto p=point(*party);
    g.disc(p,11,dark,.91f,false);
    g.mark(war.stage==WarStage::Scout?Mark::Eye:envoysOut()?Mark::Laurel:Mark::Helmet,p,17,cream);
  }
  if(town().watch.alert(w.tick)){
    auto p=point(town().watch.lastSeen);
    g.ring(p,10,10,red,.91f);
    g.mark(Mark::Swords,p,16,red);
  }
  auto onMap=[&](Point p){
    auto at=point(ground(p));
    return Point{std::clamp(at.x,map.x,map.x+map.w),std::clamp(at.z,map.y,map.y+map.h)};
  };
  Point corners[]{onMap({0,0}),onMap({g.width,0}),onMap({g.width,g.height}),onMap({0,g.height})};
  for(int i=0;i<4;i++)g.line(corners[i],corners[(i+1)%4],cream,.82f);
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
    auto p=project(o.p,o.radius()+.84f);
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
    if(pending.kind==Kind::Wall){
      auto a=project(pending.site,.22f);
      for(int i=0;i<pending.sections;++i){
        auto b=project(pending.at(i),.22f);
        if(i)g.line(a,b,brass,.8f,3.f);
        g.disc(b,3.f,gold,1,false);a=b;
      }
    }else ring(pending.site,spec(pending.kind).radius,brass);
    g.mark(Mark::Flag,project(pending.site,1.08f),22,gold);
  }
  if(plan!=Kind::Count&&!covered(mouse)&&mouse.x>427&&mouse.z>85&&mouse.z<g.height-94){
    auto p=ground(mouse);
    if(plan==Kind::Wall){
      auto path=town().wallLine(w,session.local,drag?planStart:p,p);
      bool valid=path.sections>0&&path.sections<=Proposal::maximum;
      bool funded=side().stock[2]>=path.stone();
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
        format("{} {}    /    {} stone{}",path.sections,path.sections==1?"section":"sections",path.stone(),
               !valid?"    /    Blocked":!funded?(queue?"    /    Gather":"    /    Short"):"");
      float width=g.length(text,Font::Bold)+26;
      float x=std::clamp(mouse.x,14+width*.5f,g.width-14-width*.5f);
      float y=std::max(111.f,mouse.z-54.f);
      g.panel({x-width*.5f,y-16,width,32});
      g.text(x,y,text,valid&&(funded||queue)?gold:red,Font::Bold,Aln::Middle);
    }else{
      bool clear=w.canPlace(session.local,plan,p)&&!town().reserved(plan,p);
      ring(p,spec(plan).radius,clear?green:red);
    }
  }
  for(int id:selected)if(w.valid(id)){
    auto& o=w.objects[id];
    if(!o.active())continue;
    auto p=project(o.p,2.29f);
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
  if(w.valid(site)&&!mobile(w.objects[site].kind)){
    auto& o=w.objects[site];
    if(o.owner!=session.local&&w.sight[session.local].at(o.p)!=2){site=0;return;}
    ring(o.p,o.radius(),gold);
    auto label=objectName(o.kind);
    if(resource(o.kind)&&(o.owner<0||o.owner==session.local))label+=format("   /   {} left",o.amount);
    else if(building(o.kind))label+=format("   /   {} of {} HP",o.hp,o.maxHp);
    float width=g.length(label,Font::Bold)+45;
    float mid=g.width*.5f;
    g.panel({mid-width*.5f,93,width,37});
    g.text(mid,111,label,cream,Font::Bold,Aln::Middle);
  }
}
} // namespace battle::rts
