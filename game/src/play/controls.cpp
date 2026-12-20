#include "council.hpp"
#include "map_surface.hpp"

namespace battle::rts {
// Bindings are local selection shortcuts. They contain only resident IDs,
// never snapshot pointers, and issue no orders to the host on their own.
bool Council::ownSoldier(int id)const{
  const auto& w=world();
  return w.valid(id)&&w.objects[id].owner==session.local&&(military(w.objects[id].kind)||w.objects[id].levy);
}
bool Council::onDelivery(const Resident& r)const{
  return r.post.spoils||(r.post.duty==Duty::Expedition&&envoysOut());
}
bool Council::canDirect(int id)const{
  const auto& w=world();
  return w.valid(id)&&w.objects[id].owner==session.local&&mobile(w.objects[id].kind)&&
         !w.objects[id].controlled()&&town().control.resident!=id&&town().find(id);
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
    std::erase_if(group,[this](int id){return !canDirect(id);});
  // Work can change between orders. Groups follow the person through a shift.
  if(activeGroup>=0){
    std::erase_if(selected,[this](int id){return !canDirect(id);});
    if(selected.empty())activeGroup=-1;
  }
}
void Council::saveGroup(int slot){
  if(world().finished()||side().defeated>=0)return;
  std::vector<int> members;
  for(int id:selected)
    if(canDirect(id)&&members.size()<maxSelection)members.push_back(id);
  if(members.empty()){
    session.message("Select residents to save a group.");
    return;
  }
  controlGroups[slot]=std::move(members);
  activeGroup=selected==controlGroups[slot]?slot:-1;
}
void Council::recallGroup(int slot){
  if(world().finished()||side().defeated>=0)return;
  const auto& group=controlGroups[slot];
  if(group.empty()){
    session.message(std::format("Select residents and press Ctrl + {} to save this group.",slot+1));
    return;
  }
  std::vector<int> available;
  Point sum{};
  for(int id:group)if(canDirect(id)){
    available.push_back(id);
    sum=sum+world().objects[id].p;
  }
  if(available.empty()){
    session.message("No residents in this group are available for orders.");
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
  drawer=-1;quick=false;
  if(next!=Page::Residents)workOrders=false;
  if(next!=Page::War)offer={};
  if(next!=Page::Justice)confirmExile=0;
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
  const float z=(mousePoint.z-.5f*g.height)*factor*1.7320508f;
  Point plane{float(cam.target[0])+x*c+z*s,float(cam.target[2])-x*s+z*c};
  return groundOnRay(playing()?&world().config:nullptr,plane,{s,c},float(cam.target[1]));
}
Point Council::project(Point p,float height)const{
  const float floor=playing()?mapSurface(world().config,p):heightAt(p.x,p.z);
  return g.ui(screen.project(p,floor+height));
}
bool Council::covered(Point p)const{
  return std::ranges::any_of(surfaces,[p](Box b){return b.has(p);});
}
void Council::mapMove(Point p){
  centre(chart.locate(map,p));
  follow=false;
}
void Council::direct(Point p){
  if(manoeuvre==Verb::Fishery)command({Verb::Fishery,int(Fishery::Fish),portId,clampToMap(p)});
  else if(!selected.empty()){
    const auto order=manoeuvre==Verb::Patrol?FieldOrder::Patrol:
        manoeuvre==Verb::AttackMove||manoeuvre==Verb::Target?FieldOrder::Advance:FieldOrder::Move;
    field(order,clampToMap(p));
  }
  manoeuvre=Verb::Go;
}
void Council::select(Point p,bool extend){
  if(manoeuvre==Verb::Target){
    const int id=under(p);
    if(world().valid(id)&&world().enemy(session.local,world().objects[id].owner)){
      field(FieldOrder::Attack,{},id);manoeuvre=Verb::Go;return;
    }
  }
  if(manoeuvre!=Verb::Go){direct(ground(p));return;}
  if(plan!=Kind::Count){
    auto where=ground(p);
    if(plan==Kind::Wharf)where=wharfSite(world(),session.local,where).value_or(where);
    if(barrier(plan)){
      Command order{Verb::WallLine,int(queue),int(plan),planStart};
      order.end=where;
      command(order);
    }else command({queue?Verb::Plan:Verb::Project,int(plan),0,where});
    if(!extend)plan=Kind::Count;
    return;
  }
  activeGroup=-1;
  if(distance(p,down)<6){
    if(int id=under(p)){
      focusObject(id,extend);
    }else if(!extend){
      quick=false;selected.clear();site=0;follow=false;
      if(page==Page::Residents)setPage(Page::None);
    }
    return;
  }
  if(!extend)selected.clear();
  Box b{std::min(p.x,down.x),std::min(p.z,down.z),std::abs(p.x-down.x),std::abs(p.z-down.z)};
  for(auto& r:town().adults){
    const auto& o=world().objects[r.id];
    if(!canDirect(r.id))continue;
    auto at=o.afloat?g.ui(screen.project(o.p,waterLevel+.82f)):project(o.p,.8f);
    const bool aboard=world().valid(o.inside)&&world().objects[o.inside].kind==Kind::Ram;
    if((o.active()||o.afloat||aboard)&&b.has(at)&&std::ranges::find(selected,r.id)==selected.end()&&selected.size()<maxSelection)
      selected.push_back(r.id);
  }
  if(!selected.empty())setPage(selected.size()>1?Page::Orders:Page::Residents);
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
  if(selected.empty()&&manoeuvre!=Verb::Fishery)return;
  if(map.has(p)){
    if(keys[VK_CONTROL])manoeuvre=Verb::AttackMove;
    direct(chart.locate(map,p));
    return;
  }
  if(covered(p))return;
  if(manoeuvre==Verb::Target){
    const int id=under(p);
    if(world().valid(id)&&world().enemy(session.local,world().objects[id].owner)){
      field(FieldOrder::Attack,{},id);manoeuvre=Verb::Go;return;
    }
  }
  if(manoeuvre!=Verb::Go){direct(ground(p));return;}
  int id=under(p);
  if(world().valid(id)){
    const auto& target=world().objects[id];
    if(world().enemy(session.local,target.owner)){field(FieldOrder::Attack,{},id);return;}
    // Resource and construction clicks still create paid shifts. Ctrl
    // always orders an advance even if the destination is a work site.
    if(!keys[VK_CONTROL]&&
       (resource(target.kind)||(building(target.kind)&&target.owner==session.local))&&
       std::ranges::none_of(selected,[this](int unit){return ownSoldier(unit);})){
      command({Verb::Target,0,id,target.p,selected});
      return;
    }
  }
  field(keys[VK_CONTROL]?FieldOrder::Advance:FieldOrder::Move,clampToMap(ground(p)));
}
void Council::key(int v){
  if(session.restoring()){
    if(v==VK_ESCAPE)session.cancelRestore();
    return;
  }
  if(v==VK_ESCAPE){
    if(drawer>=0){drawer=-1;return;}
    if(quick){quick=false;selected.clear();site=0;follow=false;return;}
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
  if(heroMode()){
    if(v=='V'&&town().hero.resident)viewControl.request(town().hero.resident);
    if(v==VK_SPACE&&session.authority())session.pause(!session.paused);
    if(v==VK_OEM_PLUS||v==VK_ADD)session.cycleRate();
    if(v==VK_OEM_MINUS||v==VK_SUBTRACT)session.cycleRate(-1);
    if(v==VK_TAB)hud=!hud;
    if(v=='Q'||v=='E')screen.cam.heading=(screen.cam.heading+(v=='Q'?7:1))&7;
    return;
  }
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
  if(v==VK_OEM_PLUS||v==VK_ADD)session.cycleRate();
  if(v==VK_OEM_MINUS||v==VK_SUBTRACT)session.cycleRate(-1);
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
  if(v=='A'&&keys[VK_CONTROL]){chooseGroup(0);keys['A']=false;return;}
  if(v=='B')setPage(page==Page::Orders?Page::None:Page::Orders);
  if(v=='M'&&!selected.empty()){field(FieldOrder::Muster);setPage(Page::Orders);}
  if(v=='G'){roster=false;setPage(keys[VK_SHIFT]?Page::War:Page::Watch);}
  if(v=='P'&&!selected.empty()){setPage(Page::None);manoeuvre=Verb::Patrol;follow=false;}
  if(v==VK_HOME){follow=false;centre(side().capital);}
  if(v=='Q'||v=='E')screen.cam.heading=(screen.cam.heading+(v=='Q'?7:1))&7;
  if(v=='F'&&person()){setPage(Page::Residents);follow=!follow;}
  if(v=='H'&&!selected.empty())field(FieldOrder::Hold);
  if(v=='X'&&!selected.empty())field(FieldOrder::Halt);
  if(v=='R'&&!selected.empty())field(keys[VK_CONTROL]?FieldOrder::Recall:FieldOrder::Release);
}
void Council::input(const Input& e){
  if(e.event==WM_KEYDOWN&&playing()){
    if(e.key=='0'||e.key==VK_NUMPAD0){session.requestNormal();return;}
    if(session.ballot.pending()&&(e.key=='Y'||e.key=='N')){
      session.voteNormal(e.key=='Y');
      return;
    }
    if(viewControl.active()&&session.authority()&&
       (e.key==VK_OEM_PLUS||e.key==VK_ADD||e.key==VK_OEM_MINUS||e.key==VK_SUBTRACT)){
      session.cycleRate(e.key==VK_OEM_PLUS||e.key==VK_ADD?1:-1);
      return;
    }
  }
  if(heroMode()&&heroInput(e))return;
  if(e.event==WM_KEYDOWN&&e.key=='J'&&hud&&viewControl.active()&&playing()){
    errandKey();
    return;
  }
  if(viewControl.input(e,hud)){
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
    if(playing()&&hud&&map.has(mouse)){
      if(!mapDrag)chart.zoom(chart.level+(GET_WHEEL_DELTA_WPARAM(e.key)>0?-1:1),
                             {float(screen.cam.target[0]),float(screen.cam.target[2])});
      return;
    }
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
  if(e.event==WM_MOUSEMOVE){
    auto now=g.ui(e.at);
    if(distance(now,hintOrigin)>5){hoverTime=0;hintOrigin=now;}
    showTip=true;
  }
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
    if(!playing()||heroMode())return;
    if(drawer>=0){drawer=-1;return;}
    if(map.has(mouse)){
      if(manoeuvre!=Verb::Go)direct(chart.locate(map,mouse));
      else{mapDrag=true;mapMove(mouse);}
      return;
    }
    if(!covered(mouse)){
      planStart=ground(mouse);drag=true;
    }
  }
  if(!playing())return;
  if(heroMode())return;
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
  hoverTime+=dt;
  if(!playing())return;
  if(!heroMode())refreshGroups();
  // Select every adult, including couriers and people inside a building.
  // The host settles their interrupted obligations when an order is issued.
  std::erase_if(selected,[this](int id){return !world().valid(id)||!town().find(id);});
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
  if(heroMode()){
    if(world().valid(town().hero.resident)){
      const auto& u=world().objects[town().hero.resident];
      centre(u.prev+(u.p-u.prev)*session.alpha);
    }
    return;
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
  if(follow&&page==Page::Docks){
    const auto* boat=world().skiff(portId);
    if(boat&&boat->afloat()&&selected.size()==1&&selected[0]==boat->crew){
      centre(boat->prev+(boat->p-boat->prev)*session.alpha);
      return;
    }
    follow=false;
  }
  if(follow&&person()){
    auto& o=world().objects[person()->id];
    auto p=world().valid(o.inside)?world().objects[o.inside].p:o.prev+(o.p-o.prev)*session.alpha;
    centre(p);
  }
}
} // namespace battle::rts
