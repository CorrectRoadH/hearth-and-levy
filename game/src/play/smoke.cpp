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
  auto require=[](bool ok,const char* error){if(!ok)throw std::runtime_error(error);};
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
    case 16:require(hud&&!follow,"Recenter camera");break;
  }
}
} // namespace battle::rts
