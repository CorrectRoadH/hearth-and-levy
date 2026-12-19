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
    case 30:smokeComplete=true;break;
  }
}
} // namespace battle::rts
