#include "council.hpp"

namespace battle::rts {
// Bindings are local selection shortcuts. They contain only resident IDs,
// never snapshot pointers, and issue no orders to the host on their own.
bool Council::ownSoldier(int id)const{
  const auto& w=world();
  return w.valid(id)&&w.objects[id].owner==session.local&&military(w.objects[id].kind);
}
bool Council::onDelivery(const Resident& r)const{
  return r.post.spoils||(r.post.duty==Duty::Expedition&&envoysOut());
}
bool Council::canCommand(int id)const{
  if(!ownSoldier(id))return false;
  const auto& u=world().objects[id];
  auto* r=town().find(id);
  const auto& e=town().errand;
  if(e.active()&&e.kind==ErrandKind::Escort&&e.resident==id)return false;
  return r&&u.active()&&!u.controlled()&&town().control.resident!=id&&!u.load&&
         !r->visit.active()&&!onDelivery(*r);
}
void Council::refreshGroups(){
  for(auto& group:controlGroups)
    std::erase_if(group,[this](int id){return !ownSoldier(id);});
  // Temporary duties keep the binding but cannot block the entire squad's order.
  if(activeGroup>=0){
    std::erase_if(selected,[this](int id){return !canCommand(id);});
    if(selected.empty())activeGroup=-1;
  }
}
void Council::saveGroup(int slot){
  if(world().finished()||side().defeated>=0)return;
  std::vector<int> members;
  for(int id:selected)
    if(canCommand(id)&&members.size()<maxSelection)members.push_back(id);
  if(members.empty()){
    session.message("Select available soldiers to save a group.");
    return;
  }
  controlGroups[slot]=std::move(members);
  activeGroup=selected==controlGroups[slot]?slot:-1;
}
void Council::recallGroup(int slot){
  if(world().finished()||side().defeated>=0)return;
  const auto& group=controlGroups[slot];
  if(group.empty()){
    session.message(std::format("Select soldiers and press Ctrl + {} to save this group.",slot+1));
    return;
  }
  std::vector<int> available;
  Point sum{};
  for(int id:group)if(canCommand(id)){
    available.push_back(id);
    sum=sum+world().objects[id].p;
  }
  if(available.empty()){
    session.message("No soldiers in this group are available for orders.");
    return;
  }
  if(activeGroup==slot&&selected==available)centre(sum*(1.f/float(available.size())));
  selected=std::move(available);
  site=selected.front();
  activeGroup=slot;
  follow=drag=mapDrag=pan=false;
  if(page!=Page::Watch||!roster)setPage(Page::None);
  else manoeuvre=Verb::Go;
}

void Council::setPage(Page next){
  if(next!=Page::War)offer={};
  if(page!=next){showTip=false;confirmSave=false;}
  manoeuvre=Verb::Go;
  if(next!=Page::Inventory){bag.menu={};bag.building=0;}
  if(next!=Page::Projects)plan=Kind::Count;
  page=next;
  if(next==Page::Residents&&selected.empty())if(auto* r=person())pick(r->id);
  if(next==Page::Accounts)ledgerPage=0;
}
void Council::pick(int id,bool extend){
  if(!world().valid(id))return;
  activeGroup=-1;
  site=id;
  const auto* r=town().find(id);
  if(!r){if(!extend)selected.clear();follow=false;return;}
  if(!extend)selected.clear();
  if(extend&&std::ranges::find(selected,id)!=selected.end())std::erase(selected,id);
  else if(selected.size()<maxSelection)selected.push_back(id);
  index=int(r-town().adults.data());
  page=Page::Residents;plan=Kind::Count;
}
void Council::centre(Point p){
  p=clampToMap(p);
  screen.cam.target[0]=p.x;screen.cam.target[2]=p.z;
}
Point Council::ground(Point mousePoint)const{
  auto& cam=screen.cam;
  float a=cam.heading*pi*.25f,c=std::cos(a),s=std::sin(a);
  float factor=cam.view_height/g.height;
  float x=(mousePoint.x-.5f*g.width)*factor;
  Point point{float(cam.target[0]),float(cam.target[2])};
  for(int i=0;i<4;i++){
    float z=(mousePoint.z-.5f*g.height)*factor*1.7320508f+
              (heightAt(point.x,point.z)-float(cam.target[1]))*1.41421356f;
    point={float(cam.target[0])+x*c+z*s,float(cam.target[2])-x*s+z*c};
  }
  return point;
}
Point Council::project(Point p,float height)const{
  return g.ui(screen.project(p,heightAt(p.x,p.z)+height));
}
int Council::under(Point p)const{
  const auto& w=world();
  auto hit=[&](const Object& o){return o.active()&&(o.owner==session.local||w.sight[session.local].at(o.p)==2);};
  float scale=g.height/screen.cam.view_height;
  int result=0;
  float best=std::max(16.f,.87f*scale);
  for(auto id:w.actors){
    auto& o=w.objects[id];
    if(!hit(o))continue;
    float dist=distance(p,project(o.p,.98f));
    if(dist<best){best=dist;result=id;}
  }
  if(result)return result;
  best=1.24f;
  for(auto group:{&w.structures,&w.sources})for(auto id:*group){
    auto& o=w.objects[id];
    if(!hit(o))continue;
    Point v=p-project(o.p);
    float r=std::max(8.f,o.radius()*scale);
    float above=building(o.kind)||o.kind==Kind::Tree?1.21f:.42f;
    v.z-=std::clamp(v.z,-r*above,0.f);
    float d=std::sqrt(v.x*v.x+v.z*v.z*2.15f)/r;
    if(d<best){best=d;result=id;}
  }
  return result;
}
bool Council::covered(Point p)const{
  return std::ranges::any_of(surfaces,[p](Box b){return b.has(p);});
}
void Council::mapMove(Point p){
  centre({edge*(2*(p.x-map.x)/map.w-1),edge*(2*(p.z-map.y)/map.h-1)});
  follow=false;
}
void Council::direct(Point p){
  if(!selected.empty())command({manoeuvre,0,0,clampToMap(p),selected});
  manoeuvre=Verb::Go;
}
void Council::select(Point p,bool extend){
  if(manoeuvre!=Verb::Go){direct(ground(p));return;}
  if(plan!=Kind::Count){
    auto where=ground(p);
    if(plan==Kind::Wall){
      Command order{Verb::WallLine,int(queue),0,planStart};
      order.end=where;
      command(order);
    }else command({queue?Verb::Plan:Verb::Project,int(plan),0,where});
    if(!extend)plan=Kind::Count;
    return;
  }
  activeGroup=-1;
  if(distance(p,down)<6){
    if(int id=under(p)){
      pick(id,extend);
      if(!town().find(id)){
        auto& o=world().objects[id];
        if(o.owner==session.local&&o.kind==Kind::Market)setPage(Page::Market);
        if(o.owner==session.local&&o.kind==Kind::Farm){plot=id;setPage(Page::Fields);}
        if(o.owner==session.local&&residence(o.kind)){
          for(auto& r:town().adults)if(town().families[r.family].house==id){pick(r.id);break;}
          site=id;
          stores(Store::Home,id);
        }
      }
    }else if(!extend){
      selected.clear();site=0;follow=false;
      if(page==Page::Residents)setPage(Page::None);
    }
    return;
  }
  if(!extend)selected.clear();
  Box b{std::min(p.x,down.x),std::min(p.z,down.z),std::abs(p.x-down.x),std::abs(p.z-down.z)};
  for(auto& r:town().adults){
    const auto& o=world().objects[r.id];
    if(onDelivery(r))continue;
    if(o.active()&&b.has(project(o.p,.8f))&&std::ranges::find(selected,r.id)==selected.end()&&selected.size()<maxSelection)
      selected.push_back(r.id);
  }
  if(!selected.empty())setPage(Page::Residents);
}
void Council::rightClick(Point p){
  if(hud){
    for(auto it=hits.rbegin();it!=hits.rend();++it){
      if(!it->box.has(p))continue;
      auto action=it->context;
      if(action)action();else bag.menu={};
      return;
    }
    if(bag.menu.active()){bag.menu={};return;}
  }
  if(plan!=Kind::Count){plan=Kind::Count;return;}
  if(page==Page::Watch&&!roster&&!covered(p)){
    int id=under(p);
    if(world().valid(id)&&world().objects[id].owner==session.local&&building(world().objects[id].kind)){
      command({Verb::WatchPlan,int(WatchRule::Protect),id});
      return;
    }
  }
  if(selected.empty())return;
  if(map.has(p)){
    if(keys[VK_CONTROL])manoeuvre=Verb::AttackMove;
    direct({edge*(2*(p.x-map.x)/map.w-1),edge*(2*(p.z-map.y)/map.h-1)});
    return;
  }
  if(covered(p))return;
  if(manoeuvre!=Verb::Go){direct(ground(p));return;}
  int id=under(p);
  command({id?Verb::Target:keys[VK_CONTROL]?Verb::AttackMove:Verb::Go,0,id,
      id?world().objects[id].p:clampToMap(ground(p)),selected});
}
void Council::key(int v){
  if(session.restoring()){
    if(v==VK_ESCAPE)session.cancelRestore();
    return;
  }
  if(v==VK_ESCAPE){
    if(confirmSave){confirmSave=false;return;}
    if(offer.confirming){offer.confirming=false;return;}
    if(manoeuvre!=Verb::Go){manoeuvre=Verb::Go;return;}
    if(bag.menu.active()){bag.menu={};return;}
    if(focus!=Field::None){focus=Field::None;return;}
    if(!playing()){
      if(session.online())session.leave();
      else open=false;
    }else if(plan!=Kind::Count)plan=Kind::Count;
    else if(page==Page::None)setPage(Page::Menu);
    else setPage(Page::None);
    return;
  }
  if(!playing())return;
  if(v>='1'&&v<='4'&&keys[VK_CONTROL]){
    if(hud)saveGroup(v-'1');
    return;
  }
  if(v>=VK_F1&&v<=VK_F4&&formationVisible()){
    command({Verb::Formation,v-VK_F1});
    return;
  }
  if(v==VK_TAB){hud=!hud;plan=Kind::Count;bag.menu={};}
  if(v==VK_SPACE&&session.authority())session.pause(!session.paused);
  if(v>='1'&&v<='9')setPage(Page(v-'0'));
  if(v=='I')setPage(page==Page::Inventory?Page::None:Page::Inventory);
  if(v=='L')setPage(Page::Skills);
  if(v=='U')openFamily(0);
  if(v=='T')setPage(Page::Trader);
  if(v=='J'&&hud&&page!=Page::Menu&&!bag.menu.active())errandKey();
  if(v=='V'&&person()){
    if(onDelivery(*person()))session.message("Wait for this soldier to finish the delivery.");
    else viewControl.request(person()->id);
  }
  if(v=='G'){roster=false;setPage(keys[VK_SHIFT]?Page::War:Page::Watch);}
  if(v=='P'&&!selected.empty()){setPage(Page::None);manoeuvre=Verb::Patrol;follow=false;}
  if(v==VK_HOME){follow=false;centre(side().capital);}
  if(v=='Q'||v=='E')screen.cam.heading=(screen.cam.heading+(v=='Q'?7:1))&7;
  if(v=='F'&&person()){setPage(Page::Residents);follow=!follow;}
  if(v=='H'&&!selected.empty())command({Verb::Hold,0,0,{},selected});
  if(v=='X'&&!selected.empty())command({Verb::Stop,0,0,{},selected});
  if(v=='R'&&!selected.empty())command({Verb::Release,0,0,{},selected});
}
void Council::input(const Input& e){
  if(e.event==WM_KEYDOWN&&e.key=='J'&&hud&&viewControl.active()&&playing()){
    errandKey();
    return;
  }
  if(viewControl.input(e)){
    drag=mapDrag=pan=false;keys.fill(false);
    return;
  }
  if(e.event==WM_KILLFOCUS){drag=mapDrag=pan=false;keys.fill(false);offer={};return;}
  if(e.event==WM_SYSKEYDOWN){
    if(playing()&&hud&&e.key>='1'&&e.key<='4')recallGroup(int(e.key-'1'));
    return;
  }
  if(e.event==WM_CHAR&&focus!=Field::None&&!playing()){
    auto& str=focus==Field::Address?address:nickname;
    if(e.key==VK_BACK){
      if(replace)str.clear();else if(!str.empty())str.pop_back();
      replace=false;
    }else if(e.key==VK_RETURN)focus=Field::None;
    else if(e.key>=32&&e.key<127){
      if(replace)str.clear();replace=false;
      if(str.size()<(focus==Field::Address?33:18))str+=char(e.key);
    }
    return;
  }
  if(e.event==WM_KEYUP||e.event==WM_KEYDOWN){
    if(e.key<keys.size())keys[e.key]=e.event==WM_KEYDOWN;
    if(e.event==WM_KEYDOWN)key(int(e.key));
    return;
  }
  if(e.event==WM_MOUSEWHEEL){
    if(playing()&&hud&&page==Page::Inventory&&covered(mouse)){
      int scroll=GET_WHEEL_DELTA_WPARAM(e.key)>0?-1:1;
      if(bag.menu.active()&&bag.popover.has(mouse))
        bag.menu.quantity=std::clamp(bag.menu.quantity-scroll,1,108);
      else{
        bag.menu={};
        bag.offset=std::clamp(bag.offset+scroll,0,std::max(0,bag.rows-5));
      }
      return;
    }
    if(!playing()||covered(mouse))return;
    Point before=ground(mouse);
    auto& c=screen.cam;
    c.view_height=std::clamp(c.view_height*(GET_WHEEL_DELTA_WPARAM(e.key)>0?.84f:1.19f),2.4f,90.f);
    if(!follow)centre(Point{float(c.target[0]),float(c.target[2])}+before-ground(mouse));
    return;
  }
  if(e.event==WM_CHAR)return;
  if(e.event==WM_MOUSEMOVE)showTip=true;
  mouse=g.ui(e.at);
  if(e.event==WM_LBUTTONDOWN){
    focus=Field::None;
    down=mouse;
    if(bag.menu.active()&&!bag.popover.has(mouse)){
      bag.menu={};
      if(!covered(mouse))return;
    }
    for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->box.has(mouse)){
      auto action=it->action;
      if(action)action();
      return;
    }
    if(!playing())return;
    if(map.has(mouse)){
      if(manoeuvre!=Verb::Go)direct({edge*(2*(mouse.x-map.x)/map.w-1),edge*(2*(mouse.z-map.y)/map.h-1)});
      else{mapDrag=true;mapMove(mouse);}
      return;
    }
    if(!covered(mouse)){
      planStart=ground(mouse);drag=true;
    }
  }
  if(!playing())return;
  if(e.event==WM_LBUTTONUP){
    if(drag&&(plan==Kind::Count||(!covered(mouse)&&!map.has(mouse))))select(mouse,(e.key&MK_SHIFT)!=0);
    mapDrag=drag=false;
  }
  if(e.event==WM_RBUTTONDOWN)rightClick(mouse);
  if(e.event==WM_MBUTTONDOWN){pan=true;follow=false;origin=ground(mouse);}
  if(e.event==WM_MBUTTONUP)pan=false;
  if(e.event==WM_MOUSEMOVE){
    if(mapDrag)mapMove(mouse);
    if(pan){
      auto& c=screen.cam;
      centre(Point{float(c.target[0]),float(c.target[2])}+origin-ground(mouse));
    }
  }
}
void Council::move(float dt){
  if(!playing())return;
  refreshGroups();
  // A selected party can agree to terms or collect supplies between
  // frames. A single courier remains inspectable while on the road.
  const bool multi=selected.size()>1;
  std::erase_if(selected,[this,multi](int id){
    const auto* r=town().find(id);
    return !world().valid(id)||!r||(multi&&onDelivery(*r));
  });
  int before=screen.subject;
  if(viewControl.update(dt)){
    if(!before){
      activeGroup=-1;
      selected={screen.subject};
      keys.fill(false);drag=mapDrag=pan=follow=false;
      manoeuvre=Verb::Go;plan=Kind::Count;bag.menu={};
    }
    return;
  }
  if(before){
    if(world().valid(before))centre(world().objects[before].p);
    keys.fill(false);
  }
  auto& c=screen.cam;
  float a=c.heading*pi/4.f;
  float dx=float(keys['D']||keys[VK_RIGHT])-float(keys['A']||keys[VK_LEFT]);
  float dz=float(keys['S']||keys[VK_DOWN])-float(keys['W']||keys[VK_UP]);
  if(dx||dz){
    follow=false;
    Point v{dx*std::cos(a)+dz*std::sin(a),dz*std::cos(a)-dx*std::sin(a)};
    centre(Point{float(c.target[0]),float(c.target[2])}+v.unit()*(dt*std::max(6.f,c.view_height*1.15f)));
  }
  if(follow&&person()){
    auto& o=world().objects[person()->id];
    auto p=world().valid(o.inside)?world().objects[o.inside].p:o.prev+(o.p-o.prev)*session.alpha;
    centre(p);
  }
}
} // namespace battle::rts
