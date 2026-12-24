#include "council.hpp"
#include "platform/system.hpp"
#include <chrono>

namespace battle::rts {
// Exercise the real window events and hit boxes with a hidden window.
void Council::smoke(Window& surface,int frame){
  auto key=[&](int code){
    surface.send(Signal::KeyDown,code);surface.send(Signal::KeyUp,code);
  };
  auto pixels=[&](float x,float y){return Point{std::floor(x*g.scale),std::floor(y*g.scale)};};
  auto click=[&](float x,float y){
    surface.send(Signal::LeftDown,0,pixels(x,y));
    surface.send(Signal::LeftUp,0,pixels(x,y));
  };
  auto context=[&](float x,float y){
    surface.send(Signal::RightDown,0,pixels(x,y));
    surface.send(Signal::RightUp,0,pixels(x,y));
  };
  auto require=[](bool ok,const char* error){if(!ok)throw std::runtime_error(error);};
  if(playing()&&heroMode()&&session.mode==Mode::Local){
    const auto& h=town().hero;
    switch(frame){
      case 0:
        require(h.resident&&screen.subject==h.resident&&!h.outlaw,"Hero opening");
        smokeActor=h.resident;break;
      case 47:key('B');break;
      case 53:require(journalOpen,"Open Hero journal");key('L');break;
      case 58:require(leavingTown&&!h.outlaw,"Confirm departure");key(Key::Escape);break;
      case 62:require(!journalOpen&&!leavingTown&&!h.outlaw,"Stay in town");key('B');key('L');break;
      case 67:key(Key::Enter);break;
      case 76:
        require(h.outlaw&&session.viewer()==session.local+players&&screen.subject==smokeActor&&
                town().adults.size()==1,"Controlled outlaw with a private ledger");
        key('B');break;
      case 83:key('2');break;
      case 90:require(h.order==HeroOrder::Hold,"Hold order from the band journal");key('B');break;
      case 93:key('V');break;
      case 104:require(!viewControl.active()&&!town().control.resident,"Survey as the same hero");break;
      case 139:key('V');break;
      case 151:require(viewControl.active()&&screen.subject==smokeActor,"Return to outlaw");break;
      case 194:smokeComplete=true;break;
    }
    return;
  }
  // Finds a control by its words, wherever a page puts it. The top one counts.
  auto press=[&](std::string_view label){
    const auto found=std::find_if(hits.rbegin(),hits.rend(),[&](const Hit& h){return h.action&&h.label.starts_with(label);});
    if(found==hits.rend())throw std::runtime_error(std::format("No control named {}",label));
    const auto at=found->box.centre();
    click(at.x,at.z);
  };
  if((!frame&&playing()&&page==Page::Menu&&session.mode==Mode::Local)||smokeBefore==-16){
    const auto& saved=towns.list();
    switch(frame){
      case 0:
        smokeBefore=-16;
        smokeFolder=std::filesystem::temp_directory_path()/
          ("hearth-and-levy-smoke-"+std::to_string(platform::processId())+"-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        require(!std::filesystem::exists(smokeFolder),"Save test requires an empty folder");
        towns.open(smokeFolder);
        press("Save town");return;
      case 1:require(saved.size()==1&&!saved[0].automatic,"Save from the match menu");press("Save town");return;
      case 2:require(saved.size()==2,"Every save has a file of its own");press("Saved towns");return;
      case 3:require(overlay==Overlay::Towns,"Open the saved towns");press("Delete");return;
      case 4:require(saved.size()==2&&!shelf.doomed.empty(),"Ask before deleting");press("Delete it");return;
      case 5:require(saved.size()==1,"Delete one town");key(Key::Escape);return;
      case 6:require(overlay==Overlay::None&&page==Page::Menu&&!session.paused,"Back to the menu");press("Settings");return;
      case 7:require(overlay==Overlay::Preferences&&session.paused,"The town waits for the settings");key(Key::Escape);return;
      case 8:
        require(overlay==Overlay::None&&!session.paused,"The town goes on after the settings");
        smokeActor=world().tick;press("Return to lobby");return;
      case 9:
        require(!playing()&&saved.size()==2&&saved[0].automatic&&saved[0].tick==smokeActor,"Leaving keeps the town");
        press("Continue");return;
    }
    require(frame<600,"Restore timeout");
    if(session.restoring())return;
    require(playing()&&session.paused&&world().tick==smokeActor,"Restored the wrong town");
    std::filesystem::remove_all(smokeFolder);
    smokeComplete=true;return;
  }
  if((!frame&&playing()&&page==Page::Projects&&projectGroup==3)||smokeBefore==-18){
    switch(frame){
      case 0:smokeBefore=-18;smokeActor=side().stock[3];press("Research");return;
      case 1:
        require(side().pending==1&&side().stock[3]<smokeActor,"Begin with the town charter");
        press("Give up");return;
      case 2:require(!side().pending&&side().stock[3]==smokeActor,"Give up at once for the full price");press("Research");return;
      case 3:require(side().pending==1,"Begin again");key('B');return;
      case 4:require(page==Page::Orders,"Open field orders");press("Set rally flag");return;
      case 5:
        require(page==Page::None&&manoeuvre==Verb::Rally,"Choose a place for the flag");
        for(float z=240;z<g.height-190;z+=17)for(float x=420;x<g.width-380;x+=23)
          if(world().nav.clear(ground({x,z}))&&!covered({x,z})){click(x,z);return;}
        require(false,"No open ground in view");return;
      case 6:require(side().rallied&&manoeuvre==Verb::Go,"Raise the flag");key('B');return;
      case 7:require(page==Page::Orders,"Back to field orders");press("Take the flag down");return;
      case 8:require(!side().rallied,"Take the flag down");smokeComplete=true;return;
    }
  }
  if((!frame&&overlay==Overlay::Preferences)||smokeBefore==-17){
    const auto lead=[&]{return std::ranges::find(bindings(),std::string_view("Field orders"),&Binding::label);};
    switch(frame){
      case 0:smokeBefore=-17;press("Graphics");return;
      case 1:require(chooser.chapter==Chapter::Graphics&&prefs.quality()==2,"Graphics start at High");key(Key::Down);key(Key::Left);return;
      case 2:require(prefs.quality()==1,"Lower the quality with the arrow keys");press("Restore defaults");return;
      case 3:require(prefs.quality()==2,"Restore the quality");press("Interface");return;
      case 4:
        require(chooser.chapter==Chapter::Interface,"Open the interface chapter");
        smokeActor=i18n::code()=="en";key(Key::Down);key(smokeActor?Key::Right:Key::Left);return;
      case 5:if(smokeActor&&prefs.language=="en")key(Key::Right);return;  // was that of the computer
      case 6:
        require((i18n::code()=="en")!=bool(smokeActor),"Choose another language");
        key(Key::Down);key(Key::Left);return;
      // From here on, the names of the buttons must not depend on it.
      case 7:require(prefs.scale==90&&i18n::code()==prefs.language,"Shrink the interface");press("Restore defaults");return;
      case 8:require(prefs.scale==100&&(i18n::code()=="en")!=bool(smokeActor),"Restore the interface");press("Keys");return;
      case 9:require(chooser.chapter==Chapter::Keys,"Open the keys");press("Orders");return;
      case 10:
        require(lead()!=bindings().end()&&chooser.topic==lead()->topic,"Show the keys for orders");
        press("B");return;
      case 11:require(chooser.waiting>=0,"Wait for the new key");key('K');return;
      case 12:require(prefs.meaning('K',InTown)=='B'&&chooser.waiting<0,"Move an action to another key");press("Restore defaults");return;
      case 13:require(prefs.meaning('B',InTown)=='B'&&prefs.meaning('K',InTown)!='B',"Restore the keys");key(Key::Escape);return;
      default:require(overlay==Overlay::None,"Close the settings");smokeComplete=true;return;
    }
  }
  if((!frame&&session.settings.muster&&!viewControl.active()&&
      (session.mode==Mode::Local||session.mode==Mode::Host))||smokeBefore==-15){
    auto& s=session.settings;
    if(!playing()){
      if(session.mustering())return;
      const bool hosting=session.mode==Mode::Host;
      const float y=(g.height-740)*.5f,row=y+(hosting?527:465);
      if(!frame){smokeBefore=-15;click(392,row+42);return;}
      if(frame==1){
        require(s.map==Map::Frontier&&!s.muster,"Leave the muster preset");
        click(548,row+42);return;
      }
      require(s.map==Map::Frontier&&s.muster,"Select Muster");
      if(hosting){smokeComplete=true;return;}
      require(localRivals==3,"Two teams of two");
      click(297,y+655);return;
    }
    if(session.paused){key(Key::Space);smokeBefore=-15;return;}
    if(smokeActor==0){
      smokeBefore=-15;
      require(world().config.muster&&world().tick>=Community::day*12,"Muster warm start");
      require(!controlGroups[1].empty()&&!controlGroups[2].empty()&&
              controlGroups[0].size()==controlGroups[1].size()+controlGroups[2].size(),
              "Groups for infantry, archers and the whole army");
      require(selected==controlGroups[0]&&formationVisible(),"Player can command deployed soldiers");
      smokeActor=1;
      surface.send(Signal::AltDown,'3');surface.send(Signal::AltUp,'3');return;
    }
    if(smokeActor==1){
      require(selected==controlGroups[2],"Select deployed archers");
      for(auto id:selected)require(world().objects[id].kind==Kind::Bowman,"Mixed archer group");
      key(Key::F4);smokeActor=2;return;
    }
    if(smokeActor==2){
      require(side().formation==Formation::Loose,"Set formation in the field");
      surface.send(Signal::AltDown,'1');surface.send(Signal::AltUp,'1');smokeActor=3;return;
    }
    if(smokeActor==3){
      require(selected==controlGroups[0],"Return to entire field army");
      key(Key::Home);smokeActor=4;return;
    }
    require(distance({float(screen.cam.target[0]),float(screen.cam.target[2])},side().capital)<2,
            "Return to town after mobilisation");
    smokeComplete=true;return;
  }
  if((!frame&&!playing()&&page==Page::War&&session.authority())||smokeBefore==-7){
    const bool host=session.mode==Mode::Host;
    const float y=(g.height-740)*.5f;
    const float row=y+(host?527:465);
    auto& s=session.settings;
    if(!frame){
      smokeBefore=-7;smokeHouse=!host&&!localSetup;
      if(smokeHouse){press("Local game");return;}
    }
    frame-=smokeHouse;
    if(!frame){require(host||localSetup,"Local game options");click(392,row+42);return;}
    if(frame==1){require(s.map==Map::Frontier,"Choose Frontier");click(265,row+91);return;}
    if(frame==2){require(s.limit==80,"Small town limit");click(327,row+91);return;}
    if(frame==3){require(s.limit==120,"Medium town limit");click(387,row+91);return;}
    if(frame==4){require(s.limit==200,"Large town limit");click(498,row+91);return;}
    if(frame==5){require(!s.fog,"Reveal map");click(498,row+91);return;}
    if(frame==6){
      require(s.fog,"Restore fog");
      if(host){
        for(int i=1;i<players;++i)require(s.slots[i].seat==Seat::Open,"Open LAN guest seat");
        smokeComplete=true;return;
      }
      require(localRivals==s.count()-1,"Initial local rivals");
      click(330,y+605);return;
    }
    if(frame==7){require(localRivals==2,"Two local rivals");click(269,y+605);return;}
    if(frame==8){require(localRivals==1,"One local rival");click(392,y+605);return;}
    if(frame==9){require(localRivals==3&&rivalLevel()==Seat::Normal,"Three local rivals");click(508,y+605);return;}
    if(frame==10){require(rivalLevel()==Seat::Hard,"Hard rivals");click(290,y+660);return;}
    require(playing()&&world().config.map==Map::Frontier&&world().config.limit==200&&
            world().config.count()==players,"Four-town Frontier start");
    for(int i=1;i<players;++i){
      const auto& seat=world().config.slots[i];
      require(seat.seat==Seat::Hard&&seat.team==(s.slots[0].team+i)%players,"Independent rival town");
    }
    smokeComplete=true;return;
  }
  if(playing()&&((!frame&&viewControl.active()&&smokeBefore==-11)||smokeBefore==-14)){
    const auto& e=town().errand;
    if(!frame){
      require(hud&&e.kind==ErrandKind::Build&&e.stage==ErrandStage::Offered,"No early building request");
      smokeBefore=-14;smokeActor=screen.subject;
      const auto& u=world().objects[smokeActor];
      require(interaction(world(),u,screen.lens.yaw,screen.lens.pitch)==e.site,"Look at the foundation first");
      const auto& r=*town().find(smokeActor);
      smokeHouse=r.earned;
      key('J');return;
    }
    if(frame<6)return;
    require(e.resident==smokeActor&&(e.active()||e.stage==ErrandStage::Paid),"Volunteer as the controlled worker");
    if(frame==6){
      require(e.active()&&e.reserved()&&errandTarget(),"Fund and mark a first-person request");
      surface.send(Signal::KeyDown,'E');return;
    }
    if(e.stage==ErrandStage::Paid){
      surface.send(Signal::KeyUp,'E');
      require(e.progress==e.goal&&!e.reserved()&&town().find(smokeActor)->earned>=smokeHouse+e.reward,
              "Complete construction and pay the family");
      require(std::ranges::count_if(town().history,[&](const Statement& h){
        return h.reason==Entry::BonusPaid&&h.resident==smokeActor&&h.coins==e.reward;
      })==1,"Pay the direct worker once");
      smokeComplete=true;return;
    }
    require(frame<250,"No first-person building progress");return;
  }
  if(playing()&&((frame==0&&viewControl.active())||smokeBefore==-4)){
    // One displayed frame per 1/60 s, through the same host tick and the
    // same UI hit testing as a player. No changes to the simulated people.
    if(!frame){
      smokeBefore=-4;
      smokeActor=screen.subject;
      if(session.paused)key(Key::Space);
      smokeHouse=int(screen.lens.yaw*10000);
    }
    const auto& u=world().objects[smokeActor];
    const auto& state=town().control;
    const bool canFight=u.kind!=Kind::Trader&&!u.load;
    const bool bow=u.kind==Kind::Bowman;
    auto send=[&](Signal event,int code=0){surface.send(event,code);};
    switch(frame){
      case 0:send(Signal::KeyDown,'W');send(Signal::KeyDown,Key::Shift);break;
      case 1:input({Signal::Look,0,{37,4}});break;
      case 15:
        require(int(screen.lens.yaw*10000)!=smokeHouse,"First-person aim");
        require(!canFight||state.stamina<drive::full,"Sprint stamina");
        send(Signal::KeyUp,'W');send(Signal::KeyUp,Key::Shift);break;
      case 21:send(Signal::RightDown);break;
      case 41:
        require(!canFight||bow||u.stance==Stance::Guard,"Block");
        send(Signal::RightUp);break;
      case 48:send(Signal::LeftDown);break;
      case 104:
        require(!canFight||u.stance==Stance::WindUp,"Charge or bow draw");
        send(Signal::LeftUp);break;
      case 110:
        require(!canFight||u.stance==(bow?Stance::Loose:Stance::Power),"Release");
        break;
      // Step off the line of flight to see the lodged shaft side-on.
      case 121:if(bow)send(Signal::KeyDown,'A');break;
      case 134:if(bow)send(Signal::KeyUp,'A');break;
      case 168:key('V');break;
      case 174:
        require(!viewControl.active()&&!state.resident,"Return to strategy camera");
        key('2');break;
      case 176:
        require(page==Page::Residents&&person()&&person()->id==smokeActor,"Lost resident selection");
        if(hud){
          // Exercise the visible control through the window even if its row moves.
          const auto b=std::ranges::find_if(hits,[](const Hit& h){
            return h.action&&h.label.starts_with("First person");
          });
          require(b!=hits.end(),"First-person button missing from resident page");
          const auto at=b->box.centre();
          click(at.x,at.z);
        }else key('V');
        break;
      case 182:
        require(screen.subject==smokeActor,"Resident button");
        key(Key::Space);break;
      case 184:
        require(session.paused,"Pause in first person");
        key(Key::Escape);break;
      case 188:
        require(!viewControl.active(),"Exit during pause");
        key(Key::Space);break;
      case 193:
        require(!session.paused&&!state.resident,"Resume after pause");
        key('V');break;
      case 199:
        require(screen.subject==smokeActor,"First-person shortcut");
        send(Signal::FocusLost);break;
      case 205:
        require(!state.resident&&!viewControl.active(),"Lost focus still controlling");
        key('V');break;
      case 218:
        require(screen.subject==smokeActor&&state.resident==smokeActor,"Restore first-person control");
        smokeComplete=true;break;
    }
    return;
  }
  if(playing()&&((!frame&&page==Page::Households&&showCivic)||smokeBefore==-13)){
    if(!frame){
      require(town().household(familyId)&&town().families.size()>1,"Read a family record");
      smokeBefore=-13;smokeHouse=familyId;click(375,239);return;
    }
    if(frame==1){
      require(showCivic&&town().household(familyId)&&familyId!=smokeHouse,"Next family record");
      click(56,239);return;
    }
    if(frame==2){
      require(familyId==smokeHouse,"Stable household ID");
      click(107,193);return;
    }
    if(frame==3){
      require(!showCivic&&familyId==smokeHouse,"Open this household");
      click(334,444);return;
    }
    if(frame==4){
      require(showCivic&&familyId==smokeHouse,"Trust opens the correct household");
      click(303,193);return;
    }
    if(frame==5){
      require(page==Page::Leader,"Return to town leader");
      click(235,631);return;
    }
    require(showCivic&&page==Page::Households&&town().household(familyId),"Review town duties");
    const auto& a=town().household(familyId)->civic;
    if(town().leader.duties&&frame==6){
      require(a.duty,"Review selects a household with duty");
      smokeActor=a.pardoned;
      click(121,752);return;
    }
    if(frame==7)require(!a.duty&&a.pardoned==smokeActor+1,"Pardon only the selected household");
    smokeComplete=true;return;
  }
  if(playing()&&((!frame&&page==Page::Leader)||smokeBefore==-12)){
    const auto& l=town().leader;
    if(!frame){
      require(!l.resident&&person(),"Leader candidate");
      smokeBefore=-12;smokeActor=person()->id;
      click(122,281);return;
    }
    switch(frame){
      case 1:require(l.resident==smokeActor,"Appoint the selected resident");click(132,394);return;
      case 2:require(l.goal==TownGoal::Food,"Choose food goal");click(173,502);return;
      case 3:require(l.style==LeadershipStyle::Reward,"Reward completed shifts");click(194,570);return;
      case 4:require(l.reward==3,"Raise reward");click(376,570);return;
      case 5:require(l.tax==5,"Set earnings tax");click(261,502);return;
      case 6:require(l.style==LeadershipStyle::Compel,"Compulsory shifts");click(215,670);return;
      case 7:require(l.penalty==Penalty::Fine,"Household fine");click(330,670);return;
      case 8:require(l.penalty==Penalty::Duty,"Extra duty");click(98,670);return;
      case 9:require(l.penalty==Penalty::Warning,"Restore warnings");click(349,502);return;
      case 10:require(l.entrusted()&&l.rate()<=5&&l.budget.reserve>0,"Delegate within limits");click(83,502);return;
      case 11:require(l.style==LeadershipStyle::Persuade,"Persuade residents");click(125,193);return;
      case 12:require(page==Page::Town,"Return to overview");click(304,193);return;
      case 13:require(page==Page::Leader&&l.resident==smokeActor,"Find the named leader");click(307,282);return;
      case 14:require(!l.resident,"Dismiss town leader");click(122,281);return;
      default:require(l.resident==smokeActor,"Reappoint leader");smokeComplete=true;return;
    }
  }
  if(playing()&&smokeBefore==-11){
    const auto& e=town().errand;
    if(!frame){
      require(page==Page::Town&&e.stage==ErrandStage::Offered,"Start at a live town errand");
      smokeHouse=e.serial;
      require(errandTarget().has_value(),"Errand site in sight");
      click(325,662);return;
    }
    if(frame==1){
      require(e.serial==smokeHouse&&e.stage==ErrandStage::Offered,"Locate without accepting");
      require(page==Page::Town&&hud&&!bag.menu.active(),"Town errand shortcut available");
      key('J');
      require(std::ranges::any_of(events,[](const Input& eKey){return eKey.event==Signal::KeyDown&&eKey.key=='J';}),
              "The window did not queue the errand key");
      return;
    }
    if(frame==2){
      if(e.serial!=smokeHouse||!e.active()||!town().find(e.resident)||e.reserved()<=0)
        throw std::runtime_error(std::format("Fund town errand {} (stage {}, resident {}, held {}). {}",
          e.serial,int(e.stage),e.resident,e.reserved(),session.notice>0?session.status:"No host notice"));
      smokeActor=e.resident;
      click(325,627);return;
    }
    if(frame==3){
      require(e.active()&&e.resident==smokeActor&&page==Page::Town,"Track the assigned resident");
      click(325,662);return;
    }
    require(!e.active()&&!e.reserved(),"Release the errand bonus");smokeComplete=true;return;
  }
  if(playing()&&((page==Page::Watch&&!roster&&!frame)||smokeBefore==-9)){
    const auto& orders=town().watch;
    if(!frame){smokeBefore=-9;surface.send(Signal::KeyDown,Key::Shift);}
    if(frame<8){require(orders.guards==frame*5,"Guard increments of five");click(376,339);return;}
    if(frame<12){
      require(orders.guards==40&&orders.archers==(frame-8)*5,"Archer increments of five");
      click(376,390);return;
    }
    if(frame==12){require(orders.guards==40&&orders.archers==20,"Large watch order");click(276,339);return;}
    if(frame==13){
      require(orders.guards==35,"Lower watch minimum by five");
      click(376,339);surface.send(Signal::KeyUp,Key::Shift);return;
    }
    require(orders.guards==40&&orders.archers==20,"Restore watch order");
    smokeComplete=true;return;
  }
  if(playing()&&((page==Page::Watch&&roster&&!frame)||smokeBefore==-8)){
    const auto box=formationBox();
    if(!frame){smokeBefore=-8;click(90,655);return;}
    if(frame==1){
      require(formationVisible(),"Formation selector");
      for(int id:selected)require(canCommand(id),"Watch selection must exclude envoys and couriers");
      click(box.x+165,box.y+53);return;
    }
    if(frame==2){require(side().formation==Formation::Column,"Column formation");key(Key::F3);return;}
    if(frame==3){require(side().formation==Formation::Square,"Square shortcut");click(box.x+165,box.y+96);return;}
    if(frame==4){require(side().formation==Formation::Loose,"Loose formation");key(Key::F1);return;}
    auto save=[&](int digit){
      surface.send(Signal::KeyDown,Key::Control);key(digit);surface.send(Signal::KeyUp,Key::Control);
    };
    auto clearSelection=[&]{
      for(float z=148;z<g.height-170;z+=30)for(float x=455;x<g.width-275;x+=30){
        Point p=g.ui({float(int(x*g.scale)),float(int(z*g.scale))});
        if(!covered(p)&&!under(p)){click(x,z);return;}
      }
      throw std::runtime_error("No empty ground to deselect");
    };
    const auto groups=groupBox();
    if(frame==5){
      require(side().formation==Formation::Line,"Line shortcut");
      if(selected.empty()){
        for(const auto& r:town().adults)require(!canCommand(r.id),"Select available soldiers");
        smokeComplete=true;return;
      }
      save('1');return;
    }
    if(frame==6){
      require(controlGroups[0]==selected&&page==Page::Watch,"Save all soldiers without switching panels");
      click(210,655);return;
    }
    if(frame==7){if(!selected.empty())save('2');return;}
    if(frame==8){require(controlGroups[1]==selected,"Save guard group");click(330,655);return;}
    if(frame==9){if(!selected.empty())save('3');return;}
    if(frame==10){require(controlGroups[2]==selected,"Save archer group");key('1');return;}
    if(frame==11){require(page==Page::Town,"Plain number opens town");clearSelection();return;}
    if(frame==12){
      require(selected.empty(),"Clear military selection");
      surface.send(Signal::AltDown,'1');surface.send(Signal::AltUp,'1');
      return;
    }
    if(frame==13){
      require(!selected.empty()&&selected==controlGroups[0]&&page==Page::None,"Alt+1 selects soldiers");
      click(groups.x+190,groups.y+48);return;
    }
    if(frame==14){
      require(controlGroups[3]==selected,"Save with empty group button");
      context(groups.x+190,groups.y+48);return;
    }
    if(frame==15){require(controlGroups[3].empty(),"Clear a group");clearSelection();return;}
    if(frame==16){require(selected.empty(),"Deselect bound soldiers");click(groups.x+34,groups.y+48);return;}
    if(frame==17){require(!selected.empty()&&selected==controlGroups[0],"Select with group button");key('G');return;}
    if(frame==18){click(330,258);return;}
    require(page==Page::Watch&&roster&&activeGroup==0,"Inspect selected group");
    smokeComplete=true;return;
  }
  if(playing()&&((!frame&&page==Page::War&&offer.attacker>=0)||smokeBefore==-10)){
    if(!frame){
      smokeBefore=-10;smokeActor=offer.attacker;smokeHouse=offer.notice.tick;
      click(126,475);return;
    }
    const auto& raid=town().war.incoming[smokeActor];
    if(frame==1){
      require(raid.tick==smokeHouse,"An initial offer must not pay the demand");
      if(town().balance(side(),raid.good)<raid.quantity){
        require(!offer.confirming,"Terms require town stock");smokeComplete=true;return;
      }
      require(offer.confirming,"Review the reservation");click(126,475);return;
    }
    if(frame==2){
      require(!offer.confirming&&raid.tick==smokeHouse,"Cancel terms without payment");
      click(126,475);return;
    }
    if(frame==3){
      require(offer.confirming&&raid.tick==smokeHouse,"Confirm the same demand");
      click(310,475);return;
    }
    require(!raid.tick&&!offer.confirming,"Settle this raid");smokeComplete=true;return;
  }
  if(playing()&&((page==Page::War&&frame==0)||smokeBefore==-5||smokeBefore==-6)){
    auto& war=town().war;
    if(!frame)smokeBefore=-5;
    if(!frame&&needsWarConsent()){
      smokeBefore=-6;click(123,730);return;
    }
    if(smokeBefore==-6){
      if(frame==1){require(war.approved,"Approve household petition");click(123,730);return;}
      if(frame==2)require(war.outcome==WarOutcome::Recalled&&!war.approved,"Recall expedition");
      frame-=2;
    }
    if(!frame){click(220,650);return;}
    if(frame==1){require(war.policy==WarPolicy::Delegate,"Delegate war decisions");click(335,650);return;}
    if(frame==2){require(war.policy==WarPolicy::Defend,"Defend the town");click(95,650);return;}
    if(frame==3){require(war.policy==WarPolicy::Consult,"Restore consultation");click(335,258);return;}
    if(frame==4){require(page==Page::Watch&&roster,"War council to roster");click(216,258);return;}
    if(frame==5){require(page==Page::War,"Roster to war council");key('G');return;}
    if(frame==6){
      require(page==Page::Watch&&!roster,"Return to watch orders");
      surface.send(Signal::KeyDown,Key::Shift);key('G');surface.send(Signal::KeyUp,Key::Shift);
      return;
    }
    if(frame==7){require(page==Page::War,"War council shortcut");click(285,390);return;}
    require(page==Page::Market&&good==Resource::Ore,"Trade scarce ore");
    smokeComplete=true;return;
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
    auto event=[&](Signal type,Point p){
      surface.send(type,type==Signal::LeftUp?0:Held::Left,pixels(p.x,p.z));
    };
    if(frame==0){smokeBefore=-1;press("Defence");return;}
    if(frame==1){require(projectGroup==2,"Defence projects");click(94,350);return;}
    if(frame==2){
      require(plan==Kind::Wall,"Wall tool");
      for(float z=255;z<g.height-185;z+=21)for(float x=481;x<g.width-371;x+=28){
        Point a{x,z},b{x+g.height/screen.cam.view_height*3.68f,z};
        auto line=town().wallLine(world(),session.local,ground(a),ground(b));
        bool clear=line.sections==3;
        for(int i=0;i<line.sections;++i)clear&=world().canPlace(session.local,Kind::Wall,line.at(i));
        if(!clear)continue;
        event(Signal::LeftDown,a);event(Signal::Move,b);return;
      }
      require(false,"No visible site for a short wall");
    }
    if(frame==3){require(drag,"Wall drag");event(Signal::LeftUp,mouse);return;}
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
    case 0:if(!playing())click(290,g.height*.5f+290);break;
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
    case 11:require(plan==Kind::House,"Building tool");key(Key::Escape);break;
    case 12:require(plan==Kind::Count,"Cancel placement");key(Key::Space);break;
    case 13:require(session.paused,"Host pause");key(Key::Space);key('6');break;
    case 14:require(!session.paused&&page==Page::Accounts,"Resume and inspect accounts");key(Key::Tab);break;
    case 15:require(!hud,"Toggle town interface");key(Key::Tab);key(Key::Home);break;
    case 16:require(hud&&!follow,"Recenter camera");key('I');break;
    case 17:require(page==Page::Inventory,"Open inventory");context(121,400);break;
    case 18:require(bag.menu.good==Resource::Food,"Right-click item");click(661,bag.popover.y+106);break;
    case 19:require(bag.menu.quantity==2,"Select quantity");key(Key::Escape);break;
    case 20:require(!bag.menu.active()&&page==Page::Inventory,"Dismiss without ordering");click(201,191);break;
    case 21:require(bag.store==Store::Personal,"Personal belongings");context(145,462);break;
    case 22:require(bag.menu.serial>0&&bag.menu.good==Resource::Shirt,"Inspect fitted shirt");click(577,bag.popover.y+317);break;
    case 23:require(page==Page::Clothing&&draft.slot==people::Slot::Shirt,"Choose garment");click(377,400);break;
    case 24:click(104,718);break;
    case 25:require(person()->preferenceOrder==draft,"Tailor preference");key('L');break;
    case 26:require(page==Page::Skills,"Life skills");key('I');break;
    case 27:click(91,193);break;
    case 28:context(172,402);break;
    case 29:require(bag.menu.good==Resource::Food,"Town stores");break;
    case 30:key(Key::Escape);key('G');break;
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
