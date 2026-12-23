#include "session.hpp"
#include "town/view.hpp"
#include <format>
#include <fstream>
namespace battle::rts {
using namespace wire;
namespace {
constexpr std::string_view strangerNotice="This match waits for its former players. Join under the name you had.";
}
Session::Session(){peers.fill(-1);}
bool Session::welcomeBack(int peer,const std::string& name){
  for(int i=1;i<players;i++)if(awaits(i)&&awaited->slots[i].name==name){
    settings.slots[i]=awaited->slots[i];settings.slots[i].ready=false;
    peers[peer]=i;deadline[peer]=0;
    return true;
  }
  return false;
}
void Session::turnAway(int peer,std::string_view why,uint32_t version){
  Writer msg(Message::Reject,version);msg.text(why);
  io.send(peer,msg.data);removed(peer);
}
void Session::message(std::string text){status=std::move(text);notice=4;}
bool Session::host(int requested,bool loopback){
  if(mode!=Mode::Local || world || restoring())return false;
  if(!io.listen(requested,loopback)){
    message("Could not host on this port. It may be in use.");return false;
  }
  mode=Mode::Host;
  message(loopback?"Hosting on this computer only.":"Hosting. Share your address with the other players.");
  return true;
}
bool Session::join(std::string addr,std::string player,Faction faction){
  if(world||mode!=Mode::Local||restoring())return false;
  if(int(faction)>=factionCount(Seat::Human)){message("Choose a player faction.");return false;}
  if(!io.dial(addr)){message("Enter the host's IPv4 address, with an optional port.");return false;}
  profile_={Seat::Human,faction,1,std::move(player),false,settings.slots[0].hero};
  mode=Mode::Connecting;reached=false;deadline[0]=clock+9;message("Connecting to "+addr);
  return true;
}
void Session::leave(std::string reason){
  resetBallot();
  recovery.reset();
  awaited.reset();
  std::string name=local>=0&&local<players?settings.slots[local].name:"Player";
  community.reset();privateView={};incoming.clear();
  io.close();peers.fill(-1);deadline.fill(0);world.reset();chat.clear();
  local=0;settings={};settings.slots[0].name=name;
  mode=Mode::Local;paused=false;speed=1;leavers=0;batch.clear();journal.clear();
  message(std::move(reason));
}
void Session::broadcast(const Writer& msg){
  if(mode==Mode::Host)for(int i=0;i<int(peers.size());i++)if(peers[i]>0)io.send(i,msg.data);
}
void Session::changed(){
  if(mode!=Mode::Host || world)return;
  for(int i=0;i<int(peers.size());i++)if(peers[i]>0){
    Writer update(Message::Lobby);update.byte(peers[i]);update.settings(settings);io.send(i,update.data);
  }
}
void Session::await(const Settings& saved,unsigned gone){
  if(!authority()||world||restoring())return;
  const auto lobby=settings;
  awaited=saved;
  settings=saved;
  for(int i=1;i<players;++i)if(saved.slots[i].seat==Seat::Human){
    vacate(i);
    if(gone&(1u<<i))awaited->slots[i].seat=settings.slots[i].seat=Seat::Normal;
  }
  settings.slots[0].ready=true;
  // Guests who are here already move to their former seats.
  for(int id=0;id<int(peers.size());++id)if(peers[id]>0){
    const auto name=lobby.slots[peers[id]].name;
    peers[id]=-1;
    if(!welcomeBack(id,name))turnAway(id,strangerNotice);
  }
  changed();
}
void Session::ready(Slot profile){
  if(world||profile.name.size()>18||profile.name.empty())return;
  profile.seat=Seat::Human;
  if(!profile.validFaction())return;
  if(mode==Mode::Guest){
    Writer msg(Message::Profile);msg.slot(profile);io.send(0,msg.data);
  }else if(authority()){
    profile.ready=true;settings.slots[0]=profile;changed();
  }
}
void Session::begin(bool settlement){
  resetBallot();
  community.reset();privateView={};incoming.clear();
  if(settlement){
    if(authority()){
      world=std::make_unique<World>(settings,Community::found);
      community=std::make_unique<Community>(*world);
      if(settings.muster)community->openMuster();
    }else{
      // The joining machine has no map generator, resident AI or production queue.
      world=std::make_unique<World>(settings,[](World& w){w.managed=true;});
    }
  }else world=std::make_unique<World>(settings);
  founding=settings;
  // What happened before the opening is history by now.
  world->news.clear();reported=world->told;
  batch.clear();journal.clear();journalIds=0;lostHistory=false;accumulated=0;alpha=0;verified=0;owed=0;stride=gap=1;
  paused=false;speed=1;leavers=0;status.clear();
}
bool Session::canStart(bool settlement){
  if(!authority()||world||restoring())return false;
  if(!settlement&&std::ranges::any_of(settings.slots,&Slot::hero)){message("Hero mode requires towns.");return false;}
  if(!settlement&&settings.muster){message("Muster requires a Frontier town.");return false;}
  if(!settings.valid()){message("Add an opponent on a different team.");return false;}
  for(const auto& p:settings.slots)if(p.seat==Seat::Human&&!p.ready){message("Waiting for players to ready up.");return false;}
  return true;
}
bool Session::start(bool settlement){
  if(!canStart(settlement))return false;
  Writer beginMsg(settlement?Message::Found:Message::Begin);beginMsg.settings(settings);
  begin(settlement);
  if(settlement&&mode==Mode::Host)beginMsg.canopy(world->canopy);
  broadcast(beginMsg);
  if(community)publish();
  return true;
}
void Session::lobby(){
  if(!authority())return;
  resetBallot();
  recovery.reset();
  awaited.reset();
  community.reset();incoming.clear();
  world.reset();batch.clear();journal.clear();leavers=0;
  for(int i=1;i<players;i++)if(settings.slots[i].seat==Seat::Human)settings.slots[i].ready=false;
  broadcast(Writer(Message::Return));changed();
  paused=false;speed=1;
}
bool Session::sameSide(int a,int b)const{
  if(a==b)return true;
  if(community&&(community->view(a).hero.outlaw||community->view(b).hero.outlaw))return false;
  return settings.slots[a].team==settings.slots[b].team;
}
void Session::line(int source,std::string text,bool allies){
  if(text.empty()||text.size()>100)return;
  // Words for one side never reach the others, not even the host's screen.
  if(mode!=Mode::Host||!allies||sameSide(0,source)){
    chat.push_back({source,text,allies,clock});
    if(chat.size()>40)chat.pop_front();
  }
  if(mode==Mode::Host){
    Writer send(Message::ChatLine);send.byte(source);send.byte(allies);send.text(text);
    for(int i=0;i<int(peers.size());i++)
      if(peers[i]>0&&(!allies||sameSide(peers[i],source)))io.send(i,send.data);
  }
}
void Session::say(std::string text,bool allies){
  if(text.empty()||text.size()>100)return;
  if(mode==Mode::Guest){Writer send(Message::Chat);send.byte(allies);send.text(text);io.send(0,send.data);}
  else if(mode==Mode::Host)line(0,std::move(text),allies);
}
void Session::command(Command cmd){
  if(!world||world->finished()||cmd.ids.size()>maxSelection)return;
  if(world->managed){
    // In a transfer, ids[1] identifies the last home the sender saw.
    // Zero is the explicit camp address before the first house is finished.
    auto invalidIds=[&]{
      for(size_t i=0;i<cmd.ids.size();++i){
        auto id=cmd.ids[i];
        if(id==0&&i==1&&(cmd.verb==Verb::Allocate||cmd.verb==Verb::Counter))continue;
        if(id<=0||id>=maxObjects)return true;
      }
      return false;
    };
    if(cmd.rate<0||cmd.rate>65535||cmd.value<0||cmd.value>65535||cmd.target<0||cmd.target>65535||
       !std::isfinite(cmd.p.x)||!std::isfinite(cmd.p.z)||std::abs(cmd.p.x)>edge||std::abs(cmd.p.z)>edge||
       invalidIds()){
      message("Invalid town request.");return;
    }
  }else cmd.p=clampToMap(cmd.p);
  if(authority()){
    if(batch.size()<96)batch.push_back({local,std::move(cmd)});
    else message("Order queue full.");
  }else if(mode==Mode::Guest){
    Writer msg(Message::Order);msg.command(cmd);io.send(0,msg.data);
  }
}
void Session::pause(bool value){
  if(!authority()||!world)return;
  paused=value;
  Writer msg(Message::Pause);msg.byte(value);
  msg.byte(int(std::ranges::find(speeds,speed)-speeds.begin()));broadcast(msg);
}
bool Session::rate(float value){
  if(!authority()||!world||std::ranges::find(speeds,value)==speeds.end())return false;
  if(mode==Mode::Host&&value==1.f&&speed!=1.f){
    requestNormal();
    return true;
  }
  if(ballot.pending()&&speed!=value)sendBallot(3);
  speed=value;
  pause(paused);
  return true;
}
void Session::cycleRate(int direction){
  int i=int(std::ranges::find(speeds,speed)-speeds.begin());
  rate(speeds[(i+(direction<0?3:1))%4]);
}
void Session::removed(int id){
  int slot=peers[id];peers[id]=-1;deadline[id]=0;
  io.drop(id);
  if(slot<=0)return;
  if(ballot.pending())sendBallot(3);
  if(world){
    leavers|=(1<<slot);
    if(community)std::erase_if(batch,[&](const Issued& order){return order.slot==slot;});
  }
  message(settings.slots[slot].name+" disconnected.");
  vacate(slot);
  changed();
}
// A saved match keeps the side and people of a seat for the one who had it.
void Session::vacate(int seat){
  const int team=awaited?awaited->slots[seat].team:seat;
  const auto faction=awaited?awaited->slots[seat].faction:Faction(seat%3);
  settings.slots[seat]={Seat::Open,faction,team,"",false};
}
// A view holds everything that a guest may see. If the connection is slow, the guest skips to a later one.
void Session::show(int peer){
  owed&=~(1u<<peer);
  if(peers[peer]<=0)return;
  if(io.busy(peer)){owed|=1u<<peer;return;}
  const auto msg=snapshot(*world,community->view(peers[peer]),peers[peer]);
  sendView(msg.data,[&](const Bytes& frame){io.send(peer,frame);});
}
bool Session::crowded()const{
  for(int i=0;i<int(peers.size());i++)if(peers[i]>0&&io.busy(i))return true;
  return false;
}
void Session::publish(){
  if(mode!=Mode::Host)return;
  for(int i=0;i<int(peers.size());i++)show(i);
  // Each guest hears only what concerns their own town or everyone.
  const auto& news=world->news;
  const size_t fresh=std::min<size_t>(world->told-reported,news.size());
  reported=world->told;
  for(size_t n=news.size()-fresh;n<news.size();++n){
    const auto& event=news[n];
    if(event.text.empty()||event.text.size()>100)continue;
    Writer msg(Message::News);msg.point(event.p);msg.text(event.text);
    for(int i=0;i<int(peers.size());i++)
      if(peers[i]>0&&(event.player<0||event.player==peers[i]))io.send(i,msg.data);
  }
}
void Session::settle(){
  if(community&&!world->finished()&&(leavers||!batch.empty()))turn();
}
void Session::turn(){
  if(community){
    // In the record, a seat number past the last one marks a departure.
    for(int i=1;i<players;i++)if(leavers&(1<<i)){
      community->disconnect(i);
      record({i+players,{}});
    }
    leavers=0;
    for(auto& action:batch){
      auto error=community->request(action.slot,action.cmd);
      if(error.empty()){record(std::move(action));continue;}
      if(action.slot==local)message(error);
      else for(int i=0;i<int(peers.size());i++)if(peers[i]==action.slot){
        Writer alert(Message::Notice);alert.text(error);io.send(i,alert.data);
      }
    }
    batch.clear();
    community->step();
    publish();
    return;
  }
  Writer msg(Message::Turn);
  msg.integer(world->tick);msg.byte(leavers);
  for(int i=1;i<players;i++)if(leavers&(1<<i))world->disconnect(i);
  leavers=0;
  msg.byte(int(batch.size()));
  for(auto& issue:batch){
    auto error=world->apply(issue.slot,issue.cmd);
    if(!error.empty()&&issue.slot==local)message(std::move(error));
    msg.byte(issue.slot);msg.command(issue.cmd);
    if(!online())journal.push_back({world->tick,issue});
  }
  batch.clear();world->step();
  if(world->tick%100==0||world->finished())msg.hash(world->digest());
  broadcast(msg);
}
void Session::handle(int id,Reader& r){
  if(mode==Mode::Host){
    int slot=peers[id];
    if(slot<0){
      if(r.type!=Message::Hello)throw Error{};
      auto p=r.slot();r.finish();
      if(p.seat!=Seat::Human||p.name.empty())throw Error{};
      if(awaited&&!world&&welcomeBack(id,p.name)){
        message(p.name+" is back.");changed();return;
      }
      if(!awaited)for(int i=1;i<players;i++)if(settings.slots[i].seat==Seat::Open && !world){
        p.seat=Seat::Human;p.ready=false;p.team=settings.slots[i].team;
        settings.slots[i]=p;peers[id]=i;deadline[id]=0;
        message(p.name+" joined the lobby.");changed();return;
      }
      turnAway(id,world?"Match already started.":awaited?strangerNotice:"No open player slots.");
      return;
    }
    if(r.type==Message::Chat){
      const auto allies=r.byte();
      auto s=r.text();r.finish();
      if(allies>1)throw Error{};
      if(lastChat[id]<=clock){line(slot,std::move(s),allies!=0);lastChat[id]=clock+.29;}
    }else if(r.type==Message::Profile && !world){
      auto p=r.slot();r.finish();
      if(p.seat!=Seat::Human||p.name.empty())throw Error{};
      if(awaited)settings.slots[slot].ready=p.ready;
      else{
        p.team=settings.slots[slot].team;
        settings.slots[slot]=std::move(p);
      }
      changed();
    }else if(r.type==Message::ClockRequest){
      auto serial=r.integer();auto yes=r.byte();r.finish();
      if(yes>1)throw Error{};
      cast(slot,serial,yes!=0);
    }else if(r.type==Message::Order){
      auto c=r.command();r.finish();
      // Source identity comes from the connection. A client cannot choose a
      // different player's slot, and all peers check ownership at execution.
      if(world && !world->finished() && batch.size()<96 &&
        std::ranges::count(batch,slot,&Issued::slot)<32)batch.push_back({slot,std::move(c)});
    }else if(r.type!=Message::Profile)throw Error{};
    return;
  }
  if(mode!=Mode::Guest&&mode!=Mode::Connecting)return;
  switch(r.type){
    case Message::Reject:{auto msg=r.text();r.finish();leave(msg);break;}
    case Message::Lobby:{
      if(world)throw Error{};
      int which=r.byte();auto lobby=r.settings();r.finish();
      if(which<=0||which>=players||lobby.slots[which].seat!=Seat::Human)throw Error{};
      if(mode==Mode::Connecting)message("Joined the lobby.");
      local=which;mode=Mode::Guest;settings=std::move(lobby);deadline[0]=0;
      break;
    }
    case Message::ChatLine:{
      const int source=r.byte();const auto allies=r.byte();auto text=r.text();r.finish();
      if(source>=players||allies>1)throw Error{};
      line(source,std::move(text),allies!=0);break;
    }
    case Message::Notice:{
      if(!world||!world->managed)throw Error{};
      message(r.text());r.finish();break;
    }
    case Message::News:{
      if(!world||!world->managed)throw Error{};
      const auto p=r.point();auto text=r.text();r.finish();
      world->notify(local,std::move(text),p);break;
    }
    case Message::Fragment:
    case Message::View:{
      if(!world||!world->managed)throw Error{};
      const int before=world->tick;
      if(!receiveViewFrame(r,incoming,*world,privateView,local))break;
      // Views on a slow connection cover several ticks each, and motion then takes as long.
      // A single gap is caught up at once.
      const int passed=std::clamp(world->tick-before,1,tickRate/2);
      stride=std::min(passed,gap);gap=passed;
      accumulated=0;++verified;
      break;
    }
    case Message::Found:
    case Message::Begin:{
      auto game=r.settings();
      auto trees=r.type==Message::Found?r.canopy():std::vector<CanopyTree>{};
      r.finish();
      if(mode!=Mode::Guest||world||!game.valid()||game.slots[local].seat!=Seat::Human)throw Error{};
      settings=game;begin(r.type==Message::Found);
      world->canopy=std::move(trees);
      break;
    }
    case Message::Turn:{
      if(!world||world->managed||r.integer()!=uint32_t(world->tick)||world->finished())throw Error{};
      auto gone=r.byte();
      for(int slot=1;slot<players;slot++)if(gone&(1<<slot))world->disconnect(slot);
      auto count=r.byte();
      if(count>96)throw Error{};
      for(int i=0;i<count;i++){
        int slot=r.byte();auto c=r.command();
        if(slot>=players)throw Error{};
        auto err=world->apply(slot,c);
        if(slot==local&&!err.empty())message(std::move(err));
      }
      world->step();accumulated=0;
      if(world->tick%100==0||world->finished()){
        if(r.hash()!=world->digest()){leave("The simulations diverged. Use the same build on every PC.");return;}
        ++verified;
      }
      r.finish();break;
    }
    case Message::Pause:{
      const int hold=r.byte(),index=r.byte();r.finish();
      if(!world||hold>1||index>=int(speeds.size()))throw Error{};
      paused=hold!=0;speed=speeds[index];
      break;
    }
    case Message::ClockBallot:readBallot(r);break;
    case Message::Return:r.finish();resetBallot();incoming.clear();privateView={};world.reset();paused=false;break;
    default:throw Error{};
  }
}
void Session::update(double seconds){
  clock+=seconds;notice=std::max(0.f,notice-float(seconds));
  if(mode!=Mode::Local){
    for(auto& event:io.poll()){
      if(mode==Mode::Local)break;
      int i=event.peer;
      if(event.status==Transport::Status::Connected){
        if(mode==Mode::Connecting){
          reached=true;
          Writer msg(Message::Hello);msg.slot(profile_);io.send(i,msg.data);
        }else if(mode==Mode::Host){peers[i]=-1;deadline[i]=clock+8;}
      }else if(event.status==Transport::Status::Closed){
        if(mode==Mode::Host)removed(i);
        else leave(mode!=Mode::Connecting?"Lost connection to the host.":
                   reached?"The host closed the connection. Check that everyone has version " GAME_VERSION ".":
                   "Cannot reach the host. Check the address and port.");
      }else{
        try{Reader r(event.data);handle(i,r);}
        catch(const Error&){
          const auto other=otherVersion(event.data);
          if(mode==Mode::Host){
            // The refusal carries the header of the guest's own version.
            if(other&&peers[i]<0)turnAway(i,"The host plays Hearth & Levy " GAME_VERSION ". Everyone needs the same version.",*other);
            else removed(i);
          }else leave(other?"The host plays another version of Hearth & Levy. Everyone needs " GAME_VERSION ".":
                            "Incompatible or invalid game data.");
        }
      }
    }
    for(int i=0;i<int(deadline.size());i++)if(deadline[i]>0 && clock>deadline[i]){
      if(mode==Mode::Host)removed(i);
      else leave("Connection timed out.");
    }
  }
  if(owed&&community)for(int i=0;i<int(peers.size());i++)if(owed>>i&1&&!io.busy(i))show(i);
  if(restoring()){restoreStep(false);return;}
  if(authority()&&ballot.pending()&&(!world||world->finished()||clock>=ballot.deadline))
    sendBallot(3);
  if(!world||paused||world->finished())return;
  accumulated+=seconds*speed;
  if(authority()){
    while(accumulated>=1./tickRate && !world->finished()){
      accumulated-=1./tickRate;turn();
    }
  }
  alpha=std::clamp(float(accumulated*tickRate/stride),0.f,1.f);
}
} // namespace battle::rts
