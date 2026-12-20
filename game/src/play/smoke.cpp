#include "council.hpp"

namespace battle::rts {
// Exercise the real platform event path and hit boxes with a hidden window.
void Council::smoke(Window* window,int frame){
  auto post=[&](InputEvent ev,int code=0,Point at={}){platform::postInput(window,{ev,code,at});};
  auto key=[&](int code){
    post(InputEvent::KeyDown,code);post(InputEvent::KeyUp,code);
  };
  auto click=[&](float x,float y){
    Point at{float(int(x*g.scale)),float(int(y*g.scale))};
    post(InputEvent::LeftDown,0,at);
    post(InputEvent::LeftUp,0,at);
  };
  auto context=[&](float x,float y){
    Point at{float(int(x*g.scale)),float(int(y*g.scale))};
    post(InputEvent::RightDown,0,at);
    post(InputEvent::RightUp,0,at);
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
      case 58:require(leavingTown&&!h.outlaw,"Confirm departure");key(KeyEscape);break;
      case 62:require(!journalOpen&&!leavingTown&&!h.outlaw,"Stay in town");key('B');key('L');break;
      case 67:key(KeyReturn);break;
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
  if((!frame&&playing()&&page==Page::Menu&&session.mode==Mode::Local)||smokeBefore==-16){
    const float y=(g.height-740)*.5f;
    if(!frame){
      smokeBefore=-16;
      smokeSave=std::filesystem::temp_directory_path()/
        ("hearth-and-levy-smoke-"+std::to_string(platform::processId())+"-"+std::to_string(platform::tickCountMs())+".town");
      require(!std::filesystem::exists(smokeSave),"Save test requires an empty slot");
      smokeActor=world().tick;
      click(201,344);return;
    }
    if(frame==1){
      require(std::filesystem::exists(smokeSave),"Save from match menu");
      click(200,345);return;
    }
    if(frame==2){require(confirmSave,"Confirm before overwriting");key(KeyEscape);return;}
    if(frame==3){
      require(!confirmSave&&page==Page::Menu,"Cancel overwrite");
      click(175,391);return;
    }
    if(frame==4){
      require(!playing()&&hasSave,"Saved slot available in lobby");
      click(515,y+88);return;
    }
    require(frame<600,"Restore timeout");
    if(session.restoring())return;
    require(playing()&&session.paused&&world().tick==smokeActor,"Restored the wrong town");
    std::filesystem::remove(smokeSave);smokeSave.clear();
    smokeComplete=true;return;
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
    if(session.paused){key(KeySpace);smokeBefore=-15;return;}
    if(smokeActor==0){
      smokeBefore=-15;
      require(world().config.muster&&world().tick>=Community::day*12,"Muster warm start");
      require(!controlGroups[1].empty()&&!controlGroups[2].empty()&&
              controlGroups[0].size()==controlGroups[1].size()+controlGroups[2].size(),
              "Groups for infantry, archers and the whole army");
      require(selected==controlGroups[0]&&formationVisible(),"Player can command deployed soldiers");
      smokeActor=1;
      post(InputEvent::AltKeyDown,'3');post(InputEvent::AltKeyUp,'3');return;
    }
    if(smokeActor==1){
      require(selected==controlGroups[2],"Select deployed archers");
      for(auto id:selected)require(world().objects[id].kind==Kind::Bowman,"Mixed archer group");
      key(KeyF4);smokeActor=2;return;
    }
    if(smokeActor==2){
      require(side().formation==Formation::Loose,"Set formation in the field");
      post(InputEvent::AltKeyDown,'1');post(InputEvent::AltKeyUp,'1');smokeActor=3;return;
    }
    if(smokeActor==3){
      require(selected==controlGroups[0],"Return to entire field army");
      key(KeyHome);smokeActor=4;return;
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
      if(smokeHouse){click(464,y+288);return;}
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
    if(frame==9){require(localRivals==3,"Three local rivals");click(290,y+660);return;}
    require(playing()&&world().config.map==Map::Frontier&&world().config.limit==200&&
            world().config.count()==players,"Four-town Frontier start");
    for(int i=1;i<players;++i){
      const auto& seat=world().config.slots[i];
      require(seat.seat==Seat::Normal&&seat.team==(s.slots[0].team+i)%players,"Independent rival town");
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
      post(InputEvent::KeyDown,'E');return;
    }
    if(e.stage==ErrandStage::Paid){
      post(InputEvent::KeyUp,'E');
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
      if(session.paused)key(KeySpace);
      smokeHouse=int(screen.lens.yaw*10000);
    }
    const auto& u=world().objects[smokeActor];
    const auto& state=town().control;
    const bool canFight=u.kind!=Kind::Trader&&!u.load;
    const bool bow=u.kind==Kind::Bowman;
    auto send=[&](InputEvent event,int code=0){post(event,code);};
    switch(frame){
      case 0:send(InputEvent::KeyDown,'W');send(InputEvent::KeyDown,KeyShift);break;
      case 1:input({InputEvent::RawMouse,0,{37,4}});break;
      case 15:
        require(int(screen.lens.yaw*10000)!=smokeHouse,"First-person aim");
        require(!canFight||state.stamina<drive::full,"Sprint stamina");
        send(InputEvent::KeyUp,'W');send(InputEvent::KeyUp,KeyShift);break;
      case 21:send(InputEvent::RightDown);break;
      case 41:
        require(!canFight||bow||u.stance==Stance::Guard,"Block");
        send(InputEvent::RightUp);break;
      case 48:send(InputEvent::LeftDown);break;
      case 104:
        require(!canFight||u.stance==Stance::WindUp,"Charge or bow draw");
        send(InputEvent::LeftUp);break;
      case 110:
        require(!canFight||u.stance==(bow?Stance::Loose:Stance::Power),"Release");
        break;
      // Step off the line of flight to see the lodged shaft side-on.
      case 121:if(bow)send(InputEvent::KeyDown,'A');break;
      case 134:if(bow)send(InputEvent::KeyUp,'A');break;
      case 168:key('V');break;
      case 174:
        require(!viewControl.active()&&!state.resident,"Return to strategy camera");
        key('2');break;
      case 176:
        require(page==Page::Residents&&person()&&person()->id==smokeActor,"Lost resident selection");
        if(hud){
          // Exercise the visible control through native input even if its row moves.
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
        key(KeySpace);break;
      case 184:
        require(session.paused,"Pause in first person");
        key(KeyEscape);break;
      case 188:
        require(!viewControl.active(),"Exit during pause");
        key(KeySpace);break;
      case 193:
        require(!session.paused&&!state.resident,"Resume after pause");
        key('V');break;
      case 199:
        require(screen.subject==smokeActor,"First-person shortcut");
        send(InputEvent::FocusLost);break;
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
      require(std::ranges::any_of(events,[](const Input& eKey){return eKey.event==InputEvent::KeyDown&&eKey.value=='J';}),
              "Platform did not queue the errand key");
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
    if(!frame){smokeBefore=-9;post(InputEvent::KeyDown,KeyShift);}
    if(frame<8){require(orders.guards==frame*5,"Guard increments of five");click(376,339);return;}
    if(frame<12){
      require(orders.guards==40&&orders.archers==(frame-8)*5,"Archer increments of five");
      click(376,390);return;
    }
    if(frame==12){require(orders.guards==40&&orders.archers==20,"Large watch order");click(276,339);return;}
    if(frame==13){
      require(orders.guards==35,"Lower watch minimum by five");
      click(376,339);post(InputEvent::KeyUp,KeyShift);return;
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
    if(frame==2){require(side().formation==Formation::Column,"Column formation");key(KeyF3);return;}
    if(frame==3){require(side().formation==Formation::Square,"Square shortcut");click(box.x+165,box.y+96);return;}
    if(frame==4){require(side().formation==Formation::Loose,"Loose formation");key(KeyF1);return;}
    auto save=[&](int digit){
      post(InputEvent::KeyDown,KeyControl);key(digit);post(InputEvent::KeyUp,KeyControl);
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
      post(InputEvent::AltKeyDown,'1');post(InputEvent::AltKeyUp,'1');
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
      post(InputEvent::KeyDown,KeyShift);key('G');post(InputEvent::KeyUp,KeyShift);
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
    auto event=[&](InputEvent type,Point p){
      post(type,type==InputEvent::LeftUp?0:Mod::LeftButton,{float(int(p.x*g.scale)),float(int(p.z*g.scale))});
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
        event(InputEvent::LeftDown,a);event(InputEvent::MouseMove,b);return;
      }
      require(false,"No visible site for a short wall");
    }
    if(frame==3){require(drag,"Wall drag");event(InputEvent::LeftUp,mouse);return;}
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
    case 11:require(plan==Kind::House,"Building tool");key(KeyEscape);break;
    case 12:require(plan==Kind::Count,"Cancel placement");key(KeySpace);break;
    case 13:require(session.paused,"Host pause");key(KeySpace);key('6');break;
    case 14:require(!session.paused&&page==Page::Accounts,"Resume and inspect accounts");key(KeyTab);break;
    case 15:require(!hud,"Toggle town interface");key(KeyTab);key(KeyHome);break;
    case 16:require(hud&&!follow,"Recenter camera");key('I');break;
    case 17:require(page==Page::Inventory,"Open inventory");context(121,400);break;
    case 18:require(bag.menu.good==Resource::Food,"Right-click item");click(661,bag.popover.y+106);break;
    case 19:require(bag.menu.quantity==2,"Select quantity");key(KeyEscape);break;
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
    case 30:key(KeyEscape);key('G');break;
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
