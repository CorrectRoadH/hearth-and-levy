#include "council.hpp"

namespace battle::rts {
// Exercise the real Win32 event path and hit boxes with a hidden window.
void Council::smoke(HWND window,int frame){
  auto key=[&](WPARAM code){
    SendMessageW(window,WM_KEYDOWN,code,0);SendMessageW(window,WM_KEYUP,code,0);
  };
  auto click=[&](float x,float y){
    LPARAM at=MAKELPARAM(int(x*g.scale),int(y*g.scale));
    SendMessageW(window,WM_LBUTTONDOWN,0,at);
    SendMessageW(window,WM_LBUTTONUP,0,at);
  };
  auto context=[&](float x,float y){
    LPARAM at=MAKELPARAM(int(x*g.scale),int(y*g.scale));
    SendMessageW(window,WM_RBUTTONDOWN,0,at);
    SendMessageW(window,WM_RBUTTONUP,0,at);
  };
  auto require=[](bool ok,const char* error){if(!ok)throw std::runtime_error(error);};
  if(playing()&&((frame==0&&viewControl.active())||smokeBefore==-4)){
    // One displayed frame per 1/60 s, through the same host tick and the
    // same UI hit testing as a player. No changes to the simulated people.
    if(!frame){
      smokeBefore=-4;
      smokeActor=screen.subject;
      if(session.paused)key(VK_SPACE);
      smokeHouse=int(screen.lens.yaw*10000);
    }
    const auto& u=world().objects[smokeActor];
    const auto& state=town().control;
    const bool canFight=u.kind!=Kind::Trader&&!u.load;
    const bool bow=u.kind==Kind::Bowman;
    auto send=[&](UINT event,WPARAM code=0){SendMessageW(window,event,code,0);};
    switch(frame){
      case 0:send(WM_KEYDOWN,'W');send(WM_KEYDOWN,VK_SHIFT);break;
      case 1:input({WM_INPUT,0,{37,4}});break;
      case 15:
        require(int(screen.lens.yaw*10000)!=smokeHouse,"First-person aim");
        require(!canFight||state.stamina<drive::full,"Sprint stamina");
        send(WM_KEYUP,'W');send(WM_KEYUP,VK_SHIFT);break;
      case 21:send(WM_RBUTTONDOWN);break;
      case 41:
        require(!canFight||bow||u.stance==Stance::Guard,"Block");
        send(WM_RBUTTONUP);break;
      case 48:send(WM_LBUTTONDOWN);break;
      case 104:
        require(!canFight||u.stance==Stance::WindUp,"Charge or bow draw");
        send(WM_LBUTTONUP);break;
      case 110:
        require(!canFight||u.stance==(bow?Stance::Loose:Stance::Power),"Release");
        break;
      // Step off the line of flight to see the lodged shaft side-on.
      case 121:if(bow)send(WM_KEYDOWN,'A');break;
      case 134:if(bow)send(WM_KEYUP,'A');break;
      case 168:key('V');break;
      case 174:
        require(!viewControl.active()&&!state.resident,"Return to strategy camera");
        key('2');break;
      case 176:
        require(page==Page::Residents&&person()&&person()->id==smokeActor,"Lost resident selection");
        if(hud)click(198,467);else key('V');
        break;
      case 182:
        require(screen.subject==smokeActor,"Resident button");
        key(VK_SPACE);break;
      case 184:
        require(session.paused,"Pause in first person");
        key(VK_ESCAPE);break;
      case 188:
        require(!viewControl.active(),"Exit during pause");
        key(VK_SPACE);break;
      case 193:
        require(!session.paused&&!state.resident,"Resume after pause");
        key('V');break;
      case 199:
        require(screen.subject==smokeActor,"First-person shortcut");
        send(WM_KILLFOCUS);break;
      case 205:
        require(!state.resident&&!viewControl.active(),"Lost focus still controlling");
        key('V');break;
      case 218:
        require(screen.subject==smokeActor&&state.resident==smokeActor,"Restore first-person control");
        smokeComplete=true;break;
    }
    return;
  }
  if(playing()&&page==Page::Trader&&(frame==0||smokeBefore<0)){
    auto& m=town().market;
    if(frame==0){smokeBefore=-1;smokeActor=person()->id;click(121,235);return;}
    if(frame==1){require(m.office.resident==smokeActor,"Trader appointment");click(200,349);return;}
    if(frame==2){require(m.office.domestic==TradePolicy::Tax,"Home levy");click(335,470);return;}
    if(frame==3){require(m.office.foreign==TradePolicy::Defence,"Military imports");click(105,724);return;}
    if(frame==4){require(!m.automatic,"Manual shipments");click(105,724);return;}
    require(m.automatic,"Automatic shipments");smokeComplete=true;return;
  }
  if(playing()&&page==Page::Projects&&(frame==0||smokeBefore<0)){
    auto event=[&](UINT type,Point p){
      SendMessageW(window,type,type==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(int(p.x*g.scale),int(p.z*g.scale)));
    };
    if(frame==0){smokeBefore=-1;click(331,190);return;}
    if(frame==1){require(projectGroup==2,"Defence projects");click(94,350);return;}
    if(frame==2){
      require(plan==Kind::Wall,"Wall tool");
      for(float z=255;z<g.height-185;z+=21)for(float x=481;x<g.width-371;x+=28){
        Point a{x,z},b{x+g.height/screen.cam.view_height*3.68f,z};
        auto line=town().wallLine(world(),session.local,ground(a),ground(b));
        bool clear=line.sections==3;
        for(int i=0;i<line.sections;++i)clear&=world().canPlace(session.local,Kind::Wall,line.at(i));
        if(!clear)continue;
        event(WM_LBUTTONDOWN,a);event(WM_MOUSEMOVE,b);return;
      }
      require(false,"No visible site for a short wall");
    }
    if(frame==3){require(drag,"Wall drag");event(WM_LBUTTONUP,mouse);return;}
    require(!town().plans.empty()&&town().plans.front().kind==Kind::Wall&&town().plans.front().sections==3,"Wall line input");
    smokeComplete=true;return;
  }
  if(playing()&&page==Page::Households&&(frame==0||smokeBefore<0)){
    if(frame==0){smokeBefore=-1;if(!familyId)click(90,254);return;}
    auto* family=town().household(familyId);
    require(family&&family->house,"Family settings");
    if(frame==1){click(374,496);return;}
    if(frame==2){require(family->policy.meals==4,"Family food setting");click(377,539);return;}
    if(frame==3){require(family->policy.fuel==2,"Family fuel setting");click(377,582);return;}
    if(frame==4){require(family->policy.savings==5,"Family savings setting");click(210,657);return;}
    require(family->policy.trade==Shopping::BuyOnly,"Family market setting");
    smokeComplete=true;return;
  }
  // A second path starts in a running town with housing, a market and stores.
  if(frame==0&&playing()&&world().tick>0){
    session.speed=4;
    auto& t=town();
    for(auto& r:t.adults){
      int home=t.families[r.family].house;
      auto* box=t.chest(home);
      if(!box||r.fitting||r.visit.active()||r.agreement.active()||world().objects[r.id].load)continue;
      smokeHouse=home;smokeActor=r.id;smokeBefore=box->stock[Resource::Stone];
      break;
    }
    if(!smokeActor)for(auto& r:t.adults){
      int home=t.families[r.family].house;
      if(auto* box=t.chest(home);box&&!r.fitting&&!r.visit.active()){
        smokeHouse=home;smokeActor=r.id;smokeBefore=box->stock[Resource::Stone];break;
      }
    }
    require(smokeActor>0,"Need a housed adult");
    pick(smokeActor);stores(Store::Town);bag.showEmpty=true;
    return;
  }
  if(smokeActor){
    auto* r=town().find(smokeActor);
    auto* chest=town().chest(smokeHouse);
    require(r&&chest,"Resident lost during errand");
    if(frame==1){context(124,516);return;}
    if(frame==2){require(bag.menu.good==Resource::Stone,"Stone menu");click(663,bag.popover.y+105);return;}
    if(frame==3){require(bag.menu.quantity==2,"Stone amount");click(571,bag.popover.y+213);return;}
    if(frame==4)require(r->visit.action==Allocation::ProvisionHome&&r->visit.quantity==2,"Home transfer order");
    int inside=world().objects[r->id].inside;
    smokeCollected|=inside==side().base&&r->visit.active();
    smokeEntered|=inside==smokeHouse&&r->visit.active()&&smokeCollected;
    require(frame<660,"Town errand exceeded its lifetime");
    if(r->visit.active()){
      require(chest->stock[Resource::Stone]==smokeBefore,"Remote transfer bypassed the house");
    }else if(page!=Page::Inventory||bag.store!=Store::Home){
      require(smokeCollected&&smokeEntered&&chest->stock[Resource::Stone]==smokeBefore+2,"Incomplete delivery");
      click(329,196);
    }else{
      require(!bag.menu.active(),"Stale inventory menu");
      require(chest->stock[Resource::Stone]==smokeBefore+2,"Lost home inventory");
      smokeComplete=true;
    }
    return;
  }
  switch(frame){
    case 0:if(!playing())click(290,g.height*.5f+274);break;
    case 1:require(playing(),"Failed to start a town from the lobby");key('3');break;
    case 2:require(page==Page::Contracts,"Contracts panel");click(209,229);break;
    case 3:require(town().charter==Charter::Wages,"Charter input");click(376,475);break;
    case 4:require(town().bonus[4]==1,"Quarry bonus");key('4');break;
    case 5:click(377,414);break;
    case 6:require(town().market.goal[Resource::Wood]==120,"Stock target");key('2');break;
    case 7:click(87,644);break;
    case 8:require(follow,"Follow resident");click(225,643);break;
    case 9:require(person()->freeUntil>world().tick,"Time off");key('5');break;
    case 10:click(142,225);break;
    case 11:require(plan==Kind::House,"Building tool");key(VK_ESCAPE);break;
    case 12:require(plan==Kind::Count,"Cancel placement");key(VK_SPACE);break;
    case 13:require(session.paused,"Host pause");key(VK_SPACE);key('6');break;
    case 14:require(!session.paused&&page==Page::Accounts,"Resume and inspect accounts");key(VK_TAB);break;
    case 15:require(!hud,"Toggle town interface");key(VK_TAB);key(VK_HOME);break;
    case 16:require(hud&&!follow,"Recenter camera");key('I');break;
    case 17:require(page==Page::Inventory,"Open inventory");context(121,400);break;
    case 18:require(bag.menu.good==Resource::Food,"Right-click item");click(661,bag.popover.y+106);break;
    case 19:require(bag.menu.quantity==2,"Select quantity");key(VK_ESCAPE);break;
    case 20:require(!bag.menu.active()&&page==Page::Inventory,"Dismiss without ordering");click(201,191);break;
    case 21:require(bag.store==Store::Personal,"Personal belongings");context(145,462);break;
    case 22:require(bag.menu.serial>0&&bag.menu.good==Resource::Shirt,"Inspect fitted shirt");click(577,bag.popover.y+317);break;
    case 23:require(page==Page::Clothing&&draft.slot==people::Slot::Shirt,"Choose garment");click(377,400);break;
    case 24:click(104,718);break;
    case 25:require(person()->preferenceOrder==draft,"Tailor preference");key('L');break;
    case 26:require(page==Page::Skills,"Life Skills");key('I');break;
    case 27:click(91,193);break;
    case 28:context(172,402);break;
    case 29:require(bag.menu.good==Resource::Food,"Town stores");break;
    case 30:key(VK_ESCAPE);key('G');break;
    case 31:require(page==Page::Watch&&!roster,"Open town watch");click(376,339);break;
    case 32:require(town().watch.guards==1,"Guard staffing");click(376,390);break;
    case 33:require(town().watch.archers==1,"Archer staffing");click(308,258);break;
    case 34:require(roster,"Check roster");key('U');break;
    case 35:require(page==Page::Households&&!familyId,"Household directory");click(89,265);break;
    case 36:require(familyId&&town().household(familyId),"Inspect a family");key('1');break;
    case 37:smokeComplete=true;break;
  }
}
} // namespace battle::rts
