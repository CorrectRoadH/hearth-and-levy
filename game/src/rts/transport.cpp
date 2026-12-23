#include "transport.hpp"
#include "socket.hpp"
#include <chrono>
#include <charconv>
#include <stdexcept>

namespace battle::rts {
namespace {
using Clock=std::chrono::steady_clock;
using wire::Bytes;
constexpr size_t backlogLimit=512u*1024u;
constexpr size_t outputLimit=1024u*1024u; // waiting to be sent to one peer
constexpr int maxPeers=8;
constexpr auto patience=std::chrono::seconds(12); // for a connection that takes nothing more
struct Socket {
  net::Handle fd=net::nowhere;
  Socket()=default;
  Socket(const Socket&)=delete;
  Socket& operator=(const Socket&)=delete;
  void reset(net::Handle s=net::nowhere){
    if(fd!=net::nowhere)net::shut(fd);
    fd=s;
    if(fd!=net::nowhere){
      if(!net::detach(fd)){net::shut(fd);fd=net::nowhere;return;}
      net::option(fd,IPPROTO_TCP,TCP_NODELAY,1);
      // What waits in the system is out of date when it arrives.
      net::option(fd,SOL_SOCKET,SO_SNDBUF,128*1024);
      net::probe(fd);
    }
  }
  ~Socket(){reset();}
  explicit operator bool()const{return fd!=net::nowhere;}
};
struct Peer {
  Socket socket;
  Bytes input,output;
  size_t sent=0;
  bool connecting=false,fail=false,fresh=false;
  Clock::time_point start,moved;
  void init(net::Handle fd,bool dial=false){
    socket.reset(fd);input.clear();output.clear();sent=0;connecting=dial;fail=false;fresh=true;start=moved=Clock::now();
  }
  bool connected(){
    if(!connecting)return true;
    short state=0;
    if(net::ready(socket.fd,state)>0){
      int err=0;
      net::Length bytes=sizeof(err);
      if(getsockopt(socket.fd,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&err),&bytes)!=0 || err ||
         (state&(POLLHUP|POLLERR|POLLNVAL)))fail=true;
      else connecting=false;
    }
    if(connecting && Clock::now()-start>std::chrono::seconds(7))fail=true;
    return !connecting;
  }
  void flush(){
    if(fail||connecting)return;
    while(sent<output.size()){
      const auto n=::send(socket.fd,reinterpret_cast<const char*>(output.data()+sent),int(output.size()-sent),net::sendFlags);
      if(n<=0){
        if(n==0||!net::wouldWait()||Clock::now()-moved>patience)fail=true;
        return;
      }
      sent+=size_t(n);moved=Clock::now();
    }
    output.clear();sent=0;moved=Clock::now();
  }
  void receive(int peer,std::vector<Transport::Packet>& events,bool fromHost){
    // A single 20 Hz town view can span several frames. Drain queued
    // fragments together on a guest, bounded by the existing backlog.
    // Keep the smaller per-peer command budget on a listening host.
    uint8_t buffer[16384];
    const int reads=fromHost?int(backlogLimit/sizeof(buffer)):4;
    for(int j=0;j<reads;j++){
      if(fromHost&&input.size()+sizeof(buffer)>backlogLimit)break;
      const auto n=recv(socket.fd,reinterpret_cast<char*>(buffer),sizeof(buffer),0);
      if(n<=0){
        if(n==0||!net::wouldWait())fail=true;
        break;
      }
      input.insert(input.end(),buffer,buffer+n);
      if(!fromHost&&n<int(sizeof(buffer)))break;
    }
    if(input.size()>backlogLimit){fail=true;return;}
    size_t parsed=0;
    for(int i=0;i<128&&input.size()>=parsed+2;i++){
      size_t length=input[parsed]+(int(input[parsed+1])<<8);
      if(length>wire::frameLimit||length<5){fail=true;return;}
      if(input.size()<parsed+2+length)break;
      auto ptr=input.data()+parsed+2;
      events.push_back({peer,Transport::Status::Data,Bytes(ptr,ptr+length)});
      parsed+=2+length;
    }
    if(parsed)input.erase(input.begin(),input.begin()+parsed);
  }
};
}
struct Transport::State {
  net::Library library;
  Socket listener;
  std::array<Peer,maxPeers> peers;
};
std::vector<std::string> Transport::joinAddresses()const{
  // Advertise only addresses accepted by this listener. In particular a
  // local test must not list LAN adapters when it binds only to loopback.
  sockaddr_in bound{};
  net::Length bytes=sizeof(bound);
  if(!state->listener||getsockname(state->listener.fd,reinterpret_cast<sockaddr*>(&bound),&bytes)!=0)return {};
  if(bound.sin_addr.s_addr==htonl(INADDR_LOOPBACK))return {"127.0.0.1"};
  auto result=net::addresses();
  if(result.empty())result.emplace_back("127.0.0.1");
  return result;
}
Transport::Transport():state(std::make_unique<State>()){}
Transport::~Transport(){close();}
void Transport::close(){
  state->listener.reset();
  for(auto& p:state->peers)p.socket.reset();
}
void Transport::drop(int peer){state->peers.at(peer).socket.reset();}
bool Transport::listen(int port,bool loopback){
  close();
  if(port<0 || port>65535)return false;
  auto& s=state->listener;
  s.reset(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
  if(!s)return false;
  net::claimPort(s.fd);
  sockaddr_in addr{};
  addr.sin_family=AF_INET;
  addr.sin_port=htons(uint16_t(port));addr.sin_addr.s_addr=htonl(loopback?INADDR_LOOPBACK:INADDR_ANY);
  if(::bind(s.fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==0 && ::listen(s.fd,8)==0)return true;
  s.reset();return false;
}
int Transport::port()const{
  sockaddr_in addr{};net::Length n=sizeof(addr);
  if(getsockname(state->listener.fd,reinterpret_cast<sockaddr*>(&addr),&n)!=0)return 0;
  return ntohs(addr.sin_port);
}
bool Transport::dial(const std::string& address){
  close();
  auto pos=address.find(':');
  auto host=address.substr(0,pos);
  if(host=="localhost")host="127.0.0.1";
  int port=gamePort;
  if(pos!=std::string::npos){
    auto end=address.data()+address.size();
    auto r=std::from_chars(address.data()+pos+1,end,port);
    if(r.ec!=std::errc{}||r.ptr!=end||port<1||port>65535)return false;
  }
  sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(uint16_t(port));
  if(inet_pton(AF_INET,host.c_str(),&addr.sin_addr)!=1)return false;
  auto& p=state->peers[0];
  p.init(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP),true);
  if(!p.socket)return false;
  if(::connect(p.socket.fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==0)p.connecting=false;
  else if(!net::dialling()){p.socket.reset();return false;}
  return true;
}
void Transport::send(int idx,const Bytes& body){
  Peer& p=state->peers.at(idx);
  if(!p.socket||p.fail)return;
  p.output.erase(p.output.begin(),p.output.begin()+ptrdiff_t(p.sent));p.sent=0;
  if(body.size()>wire::frameLimit||p.output.size()+body.size()+2>outputLimit){p.fail=true;return;}
  p.output.push_back(uint8_t(body.size()));p.output.push_back(uint8_t(body.size()>>8));
  p.output.insert(p.output.end(),body.begin(),body.end());p.flush();
}
bool Transport::busy(int idx)const{
  const Peer& p=state->peers.at(idx);
  return p.sent<p.output.size();
}
std::vector<Transport::Packet> Transport::poll(){
  std::vector<Packet> events;
  if(state->listener)for(int i=0;i<maxPeers;i++){
    const auto s=accept(state->listener.fd,nullptr,nullptr);
    if(s==net::nowhere)break;
    auto it=std::ranges::find_if(state->peers,[](auto& p){return !p.socket;});
    if(it==state->peers.end())net::shut(s);else it->init(s);
  }
  for(int idx=0;idx<maxPeers;idx++){
    auto& p=state->peers[idx];if(!p.socket)continue;
    if(p.connected()&&!p.fail){
      if(p.fresh){
        events.push_back({idx,Status::Connected,{}});
        p.fresh=false;
      }
      p.flush();p.receive(idx,events,!state->listener);
    }
    if(p.fail){
      events.push_back({idx,Status::Closed,{}});
      p.socket.reset();
    }
  }
  return events;
}
} // namespace battle::rts
