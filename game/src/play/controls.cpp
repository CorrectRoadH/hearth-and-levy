#include "council.hpp"
#include "map_surface.hpp"
#include <utility>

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
  if(page!=next)showTip=false;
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
  else if(manoeuvre==Verb::Rally)command({Verb::Rally,1,0,clampToMap(p)});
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
  if(selected.empty()&&manoeuvre!=Verb::Fishery&&manoeuvre!=Verb::Rally)return;
  if(map.has(p)){
    if(keys[Key::Control])manoeuvre=Verb::AttackMove;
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
    if(!keys[Key::Control]&&
       (resource(target.kind)||(building(target.kind)&&target.owner==session.local))&&
       std::ranges::none_of(selected,[this](int unit){return ownSoldier(unit);})){
      command({Verb::Target,0,id,target.p,selected});
      return;
    }
  }
  field(keys[Key::Control]?FieldOrder::Advance:FieldOrder::Move,clampToMap(ground(p)));
}
int Council::meaning(const Input& e){
  if(e.key<=0||e.key>=Key::Count)return 0;
  auto& before=meant[size_t(e.key)];
  if(e.event==Signal::KeyUp)return std::exchange(before,0);
  // Groups and "select everyone" keep their keys, as in other programs.
  const bool chord=keys[Key::Control]&&(e.key=='A'||(e.key>='1'&&e.key<='4'));
  return before=chord||focus!=Field::None?e.key:prefs.meaning(e.key,viewControl.active()?InPerson:InTown);
}
void Council::key(int v,int pressed){
  if(session.restoring()){
    if(v==Key::Escape)session.cancelRestore();
    return;
  }
  if(v==Key::Escape){
    if(drawer>=0){drawer=-1;return;}
    if(quick){quick=false;selected.clear();site=0;follow=false;return;}
    if(offer.confirming){offer.confirming=false;return;}
    if(manoeuvre!=Verb::Go){manoeuvre=Verb::Go;return;}
    if(bag.menu.active()){bag.menu={};return;}
    if(focus!=Field::None){focus=Field::None;return;}
    if(!playing()){
      if(session.mode==Mode::Connecting)session.leave();
    }else if(plan!=Kind::Count)plan=Kind::Count;
    else if(page==Page::None)setPage(Page::Menu);
    else setPage(Page::None);
    return;
  }
  if(!playing())return;
  if(heroMode()){
    if(v=='V'&&town().hero.resident)viewControl.request(town().hero.resident);
    if(v==Key::Space&&session.authority())session.pause(!session.paused);
    if(v==Key::Plus||v==Key::PadAdd)session.cycleRate();
    if(v==Key::Minus||v==Key::PadSubtract)session.cycleRate(-1);
    if(v==Key::Tab)hud=!hud;
    if(v=='Q'||v=='E')screen.cam.heading=(screen.cam.heading+(v=='Q'?7:1))&7;
    return;
  }
  if(pressed>='1'&&pressed<='4'&&keys[Key::Control]){
    if(hud)saveGroup(pressed-'1');
    return;
  }
  if(v>=Key::F1&&v<=Key::F4&&formationVisible()){
    command({Verb::Formation,v-Key::F1});
    return;
  }
  if(v==Key::Tab){hud=!hud;plan=Kind::Count;bag.menu={};}
  if(v==Key::Space&&session.authority())session.pause(!session.paused);
  if(v==Key::Plus||v==Key::PadAdd)session.cycleRate();
  if(v==Key::Minus||v==Key::PadSubtract)session.cycleRate(-1);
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
  if(pressed=='A'&&keys[Key::Control]){chooseGroup(0);keys['A']=false;return;}
  if(v=='B')setPage(page==Page::Orders?Page::None:Page::Orders);
  if(v=='M'&&!selected.empty()){field(FieldOrder::Muster);setPage(Page::Orders);}
  if(v=='G'){roster=false;setPage(keys[Key::Shift]?Page::War:Page::Watch);}
  if(v=='P'&&!selected.empty()){setPage(Page::None);manoeuvre=Verb::Patrol;follow=false;}
  if(v==Key::Home){follow=false;centre(side().capital);}
  if(v=='Q'||v=='E')screen.cam.heading=(screen.cam.heading+(v=='Q'?7:1))&7;
  if(v=='F'&&person()){setPage(Page::Residents);follow=!follow;}
  if(v=='H'&&!selected.empty())field(FieldOrder::Hold);
  if(v=='X'&&!selected.empty())field(FieldOrder::Halt);
  if(v=='R'&&!selected.empty())field(keys[Key::Control]?FieldOrder::Recall:FieldOrder::Release);
}
// One line of text at a time: a name, an address or a word to the others.
bool Council::typing(const Input& e){
  const bool enter=e.event==Signal::Text&&e.key==Key::Enter;
  if(focus==Field::None){
    if(!enter)return false;
    if(!std::exchange(enterTaken,false)&&overlay==Overlay::None&&hud&&canTalk()){
      viewControl.rest();
      talk(true);
    }
    return true;
  }
  if(e.event!=Signal::KeyDown&&e.event!=Signal::KeyUp&&e.event!=Signal::Text)return false;
  const bool chatting=focus==Field::Chat;
  auto& str=chatting?words:focus==Field::Address?address:nickname;
  const size_t most=chatting?100:focus==Field::Address?33:18;
  const auto add=[&](std::string_view text){
    if(std::exchange(replace,false))str.clear();
    for(char c:text)if(c>=32&&c<127&&str.size()<most)str+=c;
  };
  if(e.event==Signal::KeyUp){
    if(e.key>=0&&e.key<Key::Count)keys[size_t(e.key)]=false,meant[size_t(e.key)]=0;
    return true;
  }
  if(e.event==Signal::KeyDown){
    if(e.key==Key::Control)keys[Key::Control]=true;
    if(e.key==Key::Escape){if(chatting)talk(false);else focus=Field::None;}
    if(e.key==Key::Tab&&chatting)toAllies=!toAllies&&hasAllies();
    if(e.key=='V'&&keys[Key::Control]&&window)add(window->clipboard());
    return true;
  }
  if(enter){
    if(chatting){session.say(words,toAllies&&hasAllies());talk(false);}
    else focus=Field::None;
  }else if(e.key==Key::Backspace){
    if(std::exchange(replace,false))str.clear();
    else if(!str.empty())str.pop_back();
  }else if(e.key>=32&&e.key<127){
    const char c=char(e.key);
    add({&c,1});
  }
  return true;
}
void Council::input(const Input& raw){
  Input e=raw;
  if(window&&((e.event==Signal::KeyDown&&e.key==Key::F11)||(e.event==Signal::AltDown&&e.key==Key::Enter))){
    prefs.fullscreen=!prefs.fullscreen;
    return;
  }
  if(typing(e))return;
  if(e.event==Signal::KeyDown&&overlayKey(e.key))return;
  if(e.event==Signal::KeyDown||e.event==Signal::KeyUp){
    e.key=meaning(raw);
    if(!e.key)return;
  }
  if(overlay!=Overlay::None){
    // The page answers to the pointer. Whatever lies behind it does not.
    if(e.event==Signal::FocusLost)dragging={};
    else if(e.event==Signal::Wheel&&overlay==Overlay::Towns)scrollTowns(e.key>0?-1:1);
    else if(e.event!=Signal::Move&&e.event!=Signal::LeftDown&&e.event!=Signal::LeftUp)return;
  }
  if(e.event==Signal::KeyDown&&playing()){
    if(e.key=='0'||e.key==Key::Pad0){session.requestNormal();return;}
    if(session.ballot.pending()&&(e.key=='Y'||e.key=='N')){
      session.voteNormal(e.key=='Y');
      return;
    }
    if(viewControl.active()&&session.authority()&&
       (e.key==Key::Plus||e.key==Key::PadAdd||e.key==Key::Minus||e.key==Key::PadSubtract)){
      session.cycleRate(e.key==Key::Plus||e.key==Key::PadAdd?1:-1);
      return;
    }
  }
  if(e.event==Signal::FocusLost&&window&&prefs.pauseAway&&playing()&&session.mode==Mode::Local&&!session.paused&&
     !world().finished()){
    session.pause(true);
    waitingForFocus=true;
  }
  if(heroMode()&&heroInput(e))return;
  if(e.event==Signal::KeyDown&&e.key=='J'&&hud&&viewControl.active()&&playing()){
    errandKey();
    return;
  }
  if(viewControl.input(e,hud)){
    drag=mapDrag=pan=false;keys.fill(false);
    return;
  }
  if(e.event==Signal::FocusLost){
    drag=mapDrag=pan=false;keys.fill(false);offer={};
    return;
  }
  if(e.event==Signal::AltDown){
    if(playing()&&hud&&e.key>='1'&&e.key<='4')recallGroup(int(e.key-'1'));
    return;
  }
  if(e.event==Signal::KeyUp||e.event==Signal::KeyDown){
    if(size_t(e.key)<keys.size())keys[size_t(e.key)]=e.event==Signal::KeyDown;
    if(e.event==Signal::KeyDown)key(e.key,raw.key);
    return;
  }
  if(e.event==Signal::Wheel){
    if(playing()&&hud&&map.has(mouse)){
      if(!mapDrag)chart.zoom(chart.level+(e.key>0?-1:1),
                             {float(screen.cam.target[0]),float(screen.cam.target[2])});
      return;
    }
    if(playing()&&hud&&page==Page::Inventory&&covered(mouse)){
      int scroll=e.key>0?-1:1;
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
    c.view_height=std::clamp(c.view_height*(e.key>0?.84f:1.19f),2.4f,90.f);
    if(!follow)centre(Point{float(c.target[0]),float(c.target[2])}+before-ground(mouse));
    return;
  }
  if(e.event==Signal::Text)return;
  if(e.event==Signal::Move){
    auto now=g.ui(e.at);
    if(distance(now,hintOrigin)>5){hoverTime=0;hintOrigin=now;}
    showTip=true;
  }
  mouse=g.ui(e.at);
  if(dragging&&(e.event==Signal::Move||e.event==Signal::LeftUp)){
    dragging(mouse);
    if(e.event==Signal::LeftUp)dragging={};
    return;
  }
  if(e.event==Signal::LeftDown){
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
  if(e.event==Signal::LeftUp){
    if(drag&&(plan==Kind::Count||(!covered(mouse)&&!map.has(mouse))))select(mouse,(e.key&Held::Shift)!=0);
    mapDrag=drag=false;
  }
  if(e.event==Signal::RightDown)rightClick(mouse);
  if(e.event==Signal::MiddleDown){pan=true;follow=false;origin=ground(mouse);}
  if(e.event==Signal::MiddleUp)pan=false;
  if(e.event==Signal::Move){
    if(mapDrag)mapMove(mouse);
    if(pan){
      auto& c=screen.cam;
      centre(Point{float(c.target[0]),float(c.target[2])}+origin-ground(mouse));
    }
  }
}
void Council::move(float dt){
  hoverTime+=dt;
  tend(dt);
  if(!playing()){
    if(!nickname.empty())prefs.name=nickname;
    if(!address.empty())prefs.address=address;
    prefs.faction=int(session.settings.slots[session.local].faction);
  }
  viewControl.gaze={prefs.look/100.f,prefs.fieldOfView*pi/180.f,prefs.invert,prefs.calm};
  const bool rim=window&&(prefs.edges==Preferences::Edges::Always||
                          (prefs.edges==Preferences::Edges::Fullscreen&&window->fullscreen()));
  if(window)window->confine(rim&&window->fullscreen()&&playing()&&!viewControl.active()&&overlay==Overlay::None);
  if(!playing())return;
  if(waitingForFocus&&(!session.paused||window->focused())){
    waitingForFocus=false;
    if(session.paused&&overlay==Overlay::None)session.pause(false);
  }
  if(!heroMode())refreshGroups();
  // Select every adult, including couriers and people inside a building.
  // The host settles their interrupted obligations when an order is issued.
  std::erase_if(selected,[this](int id){return !world().valid(id)||!town().find(id);});
  if(overlay!=Overlay::None)return;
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
  float dx=float(keys['D']||keys[Key::Right])-float(keys['A']||keys[Key::Left]);
  float dz=float(keys['S']||keys[Key::Down])-float(keys['W']||keys[Key::Up]);
  if(const auto at=rim&&!drag&&!mapDrag&&!pan?window->pointer():std::nullopt){
    constexpr float edgeWidth=3;
    dx=std::clamp(dx+float(at->x>=screen.w-edgeWidth)-float(at->x<edgeWidth),-1.f,1.f);
    dz=std::clamp(dz+float(at->z>=screen.h-edgeWidth)-float(at->z<edgeWidth),-1.f,1.f);
  }
  if(dx||dz){
    follow=false;
    Point v{dx*std::cos(a)+dz*std::sin(a),dz*std::cos(a)-dx*std::sin(a)};
    centre(Point{float(c.target[0]),float(c.target[2])}+v.unit()*(dt*std::max(6.f,c.view_height*1.15f)*prefs.pan/100.f));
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
