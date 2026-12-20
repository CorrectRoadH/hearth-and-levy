#include "session.hpp"
#include "town/view.hpp"
#include <format>
#include <fstream>
namespace battle::rts {
using namespace wire;
Session::Session(){peers.fill(-1);}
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
  mode=Mode::Connecting;deadline[0]=clock+9;message("Connecting to "+addr);
  return true;
}
void Session::leave(std::string reason){
  resetBallot();
  recovery.reset();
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
  batch.clear();journal.clear();journalIds=0;lostHistory=false;accumulated=0;alpha=0;verified=0;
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
  community.reset();incoming.clear();
  world.reset();batch.clear();journal.clear();leavers=0;
  for(int i=1;i<players;i++)if(settings.slots[i].seat==Seat::Human)settings.slots[i].ready=false;
  broadcast(Writer(Message::Return));changed();
  paused=false;speed=1;
}
void Session::line(int source,std::string text){
  if(text.empty()||text.size()>100)return;
  chat.push_back({source,text});
  if(chat.size()>40)chat.pop_front();
  if(world)world->notify(-1,settings.slots[source].name+"   "+text,world->sides[source].capital);
  if(mode==Mode::Host){
    Writer send(Message::ChatLine);send.byte(source);send.text(text);broadcast(send);
  }
}
void Session::say(std::string text){
  if(text.empty()||text.size()>100)return;
  if(mode==Mode::Guest){Writer send(Message::Chat);send.text(text);io.send(0,send.data);}
  else if(mode==Mode::Host)line(0,std::move(text));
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
    if(community)lostHistory=true;
    if(community)std::erase_if(batch,[&](const Issued& order){return order.slot==slot;});
  }
  message(settings.slots[slot].name+" disconnected.");
  settings.slots[slot]={Seat::Open,Faction(slot%3),slot,"",false};
  changed();
}
void Session::publish(){
  if(mode!=Mode::Host)return;
  for(int i=0;i<int(peers.size());i++)if(peers[i]>0){
    int player=peers[i];
    auto msg=snapshot(*world,community->view(player),player);
    sendView(msg.data,[&](const Bytes& frame){io.send(i,frame);});
  }
}
void Session::turn(){
  if(community){
    for(int i=1;i<players;i++)if(leavers&(1<<i))community->disconnect(i);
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
      for(int i=1;i<players;i++)if(settings.slots[i].seat==Seat::Open && !world){
        p.seat=Seat::Human;p.ready=false;p.team=settings.slots[i].team;
        settings.slots[i]=p;peers[id]=i;deadline[id]=0;
        message(p.name+" joined the lobby.");changed();return;
      }
      Writer msg(Message::Reject);
      msg.text(world?"Match already started.":"No open player slots.");
      io.send(id,msg.data);removed(id);return;
    }
    if(r.type==Message::Chat){
      auto s=r.text();r.finish();
      if(lastChat[id]<=clock){line(slot,std::move(s));lastChat[id]=clock+.29;}
    }else if(r.type==Message::Profile && !world){
      auto p=r.slot();r.finish();
      if(p.seat!=Seat::Human||p.name.empty())throw Error{};
      p.seat=Seat::Human;
      p.team=settings.slots[slot].team;
      settings.slots[slot]=std::move(p);changed();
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
      int source=r.byte();auto text=r.text();r.finish();
      if(source>=players)throw Error{};
      line(source,std::move(text));break;
    }
    case Message::Notice:{
      if(!world||!world->managed)throw Error{};
      message(r.text());r.finish();break;
    }
    case Message::Fragment:
    case Message::View:{
      if(!world||!world->managed)throw Error{};
      if(receiveViewFrame(r,incoming,*world,privateView,local)){accumulated=0;++verified;}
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
          Writer msg(Message::Hello);msg.slot(profile_);io.send(i,msg.data);
        }else if(mode==Mode::Host){peers[i]=-1;deadline[i]=clock+8;}
      }else if(event.status==Transport::Status::Closed){
        if(mode==Mode::Host)removed(i);
        else leave(mode==Mode::Connecting?"Cannot reach the host. Check the address and port.":"Lost connection to the host.");
      }else{
        try{Reader r(event.data);handle(i,r);}
        catch(const Error&){
          if(mode==Mode::Host)removed(i);
          else leave("Incompatible or invalid game data.");
        }
      }
    }
    for(int i=0;i<int(deadline.size());i++)if(deadline[i]>0 && clock>deadline[i]){
      if(mode==Mode::Host)removed(i);
      else leave("Connection timed out.");
    }
  }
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
  alpha=std::clamp(float(accumulated*tickRate),0.f,1.f);
}
} // namespace battle::rts
