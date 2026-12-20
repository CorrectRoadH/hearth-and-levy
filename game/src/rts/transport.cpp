#include "transport.hpp"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <chrono>
#include <charconv>
#include <stdexcept>

namespace battle::rts {
namespace {
using Clock=std::chrono::steady_clock;
using wire::Bytes;
constexpr size_t backlogLimit=512u*1024u;
constexpr int maxPeers=8;
#ifdef _WIN32
using NativeSocket = SOCKET;
constexpr NativeSocket invalidSocket = INVALID_SOCKET;
inline void closeSocket(NativeSocket s) { closesocket(s); }
inline bool wouldBlock() { return WSAGetLastError() == WSAEWOULDBLOCK; }
#else
using NativeSocket = int;
constexpr NativeSocket invalidSocket = -1;
inline void closeSocket(NativeSocket s) { ::close(s); }
inline bool wouldBlock() { return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINPROGRESS; }
#endif
struct Socket {
  NativeSocket fd=invalidSocket;
  Socket()=default;
  Socket(const Socket&)=delete;
  Socket& operator=(const Socket&)=delete;
  void reset(NativeSocket s=invalidSocket){
    if(fd!=invalidSocket)closeSocket(fd);
    fd=s;
    if(fd!=invalidSocket){
#ifdef _WIN32
      u_long nonblock=1;
      if(ioctlsocket(fd,FIONBIO,&nonblock)==SOCKET_ERROR){closeSocket(fd);fd=invalidSocket;return;}
#else
      int flags=fcntl(fd,F_GETFL,0);
      if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0){closeSocket(fd);fd=invalidSocket;return;}
#ifdef SO_NOSIGPIPE
      int noSigPipe=1;
      setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&noSigPipe,sizeof(noSigPipe));
#endif
#endif
      int yes=1;setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&yes),sizeof(yes));
    }
  }
  ~Socket(){reset();}
  explicit operator bool()const{return fd!=invalidSocket;}
};
struct Peer {
  Socket socket;
  Bytes input,output;
  size_t sent=0;
  bool connecting=false,fail=false,fresh=false;
  Clock::time_point start;
  void init(NativeSocket fd,bool dial=false){
    socket.reset(fd);input.clear();output.clear();sent=0;connecting=dial;fail=false;fresh=true;start=Clock::now();
  }
  bool connected(){
    if(!connecting)return true;
#ifdef _WIN32
    WSAPOLLFD p{socket.fd,POLLWRNORM,0};
    if(WSAPoll(&p,1,0)>0){
      int err=0,bytes=sizeof(err);
      if(getsockopt(socket.fd,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&err),&bytes)==SOCKET_ERROR || err ||
         (p.revents&(POLLHUP|POLLERR|POLLNVAL)))fail=true;
      else connecting=false;
    }
#else
    pollfd p{socket.fd,POLLOUT,0};
    if(::poll(&p,1,0)>0){
      int err=0;socklen_t bytes=sizeof(err);
      if(getsockopt(socket.fd,SOL_SOCKET,SO_ERROR,&err,&bytes)<0 || err ||
         (p.revents&(POLLHUP|POLLERR|POLLNVAL)))fail=true;
      else connecting=false;
    }
#endif
    if(connecting && Clock::now()-start>std::chrono::seconds(7))fail=true;
    return !connecting;
  }
  void flush(){
    if(fail||connecting)return;
    while(sent<output.size()){
#if defined(_WIN32) || defined(SO_NOSIGPIPE)
      constexpr int sendFlags = 0;
#else
      constexpr int sendFlags = MSG_NOSIGNAL;
#endif
      auto n=::send(socket.fd,reinterpret_cast<const char*>(output.data()+sent),int(output.size()-sent),sendFlags);
      if(n<=0){
        if(n==0||!wouldBlock())fail=true;
        return;
      }
      sent+=size_t(n);
    }
    output.clear();sent=0;
  }
  void receive(int peer,std::vector<Transport::Packet>& events,bool fromHost){
    // A single 20 Hz town view can span several frames. Drain queued
    // fragments together on a guest, bounded by the existing backlog.
    // Keep the smaller per-peer command budget on a listening host.
    uint8_t buffer[16384];
    const int reads=fromHost?int(backlogLimit/sizeof(buffer)):4;
    for(int j=0;j<reads;j++){
      if(fromHost&&input.size()+sizeof(buffer)>backlogLimit)break;
      auto n=recv(socket.fd,reinterpret_cast<char*>(buffer),sizeof(buffer),0);
      if(n<=0){
        if(n==0||!wouldBlock())fail=true;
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
  Socket listener;
  std::array<Peer,maxPeers> peers;
};
std::vector<std::string> Transport::joinAddresses()const{
  // Advertise only addresses accepted by this listener. In particular a
  // local test must not list LAN adapters when it binds only to loopback.
  sockaddr_in bound{};
#ifdef _WIN32
  int bytes=sizeof(bound);
#else
  socklen_t bytes=sizeof(bound);
#endif
  if(!state->listener||getsockname(state->listener.fd,reinterpret_cast<sockaddr*>(&bound),&bytes)!=0)return {};
  if(bound.sin_addr.s_addr==htonl(INADDR_LOOPBACK))return {"127.0.0.1"};
  std::vector<std::string> result;
#ifdef _WIN32
  ULONG size=16384;
  std::vector<uint8_t> buf(size);
  for(int attempt=0;attempt<3;attempt++){
    auto* list=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
    auto status=GetAdaptersAddresses(AF_INET,GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|
                    GAA_FLAG_SKIP_DNS_SERVER,nullptr,list,&size);
    if(status==ERROR_BUFFER_OVERFLOW){buf.resize(size);continue;}
    if(status!=NO_ERROR)break;
    for(auto* a=list;a;a=a->Next){
      if(a->OperStatus!=IfOperStatusUp||a->IfType==IF_TYPE_SOFTWARE_LOOPBACK)continue;
      for(auto* u=a->FirstUnicastAddress;u;u=u->Next){
        auto* addr=reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr);
        char text[INET_ADDRSTRLEN]{};
        if(addr && InetNtopA(AF_INET,&addr->sin_addr,text,sizeof(text)) && !std::string_view(text).starts_with("169.254."))
          result.emplace_back(text);
      }
    }
    break;
  }
#else
  ifaddrs* list=nullptr;
  if(getifaddrs(&list)==0){
    for(auto* a=list;a;a=a->ifa_next){
      if(!a->ifa_addr||a->ifa_addr->sa_family!=AF_INET)continue;
      if(!(a->ifa_flags&IFF_UP)||(a->ifa_flags&IFF_LOOPBACK))continue;
      auto* addr=reinterpret_cast<sockaddr_in*>(a->ifa_addr);
      char text[INET_ADDRSTRLEN]{};
      if(inet_ntop(AF_INET,&addr->sin_addr,text,sizeof(text)) && !std::string_view(text).starts_with("169.254."))
        result.emplace_back(text);
    }
    freeifaddrs(list);
  }
#endif
  if(result.empty())result.emplace_back("127.0.0.1");
  return result;
}
Transport::Transport():state(std::make_unique<State>()){
#ifdef _WIN32
  WSADATA data{};
  if(WSAStartup(MAKEWORD(2,2),&data))throw std::runtime_error("Could not initialise Windows sockets.");
#endif
}
Transport::~Transport(){
  close();
#ifdef _WIN32
  WSACleanup();
#endif
}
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
  int yes=1;
#ifdef _WIN32
  setsockopt(s.fd,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&yes),sizeof(yes));
#else
  setsockopt(s.fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
#endif
  sockaddr_in addr{};
  addr.sin_family=AF_INET;
  addr.sin_port=htons(uint16_t(port));addr.sin_addr.s_addr=htonl(loopback?INADDR_LOOPBACK:INADDR_ANY);
  if(::bind(s.fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==0 && ::listen(s.fd,8)==0)return true;
  s.reset();return false;
}
int Transport::port()const{
  sockaddr_in addr{};
#ifdef _WIN32
  int n=sizeof(addr);
#else
  socklen_t n=sizeof(addr);
#endif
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
#ifdef _WIN32
  if(InetPtonA(AF_INET,host.c_str(),&addr.sin_addr)!=1)return false;
#else
  if(inet_pton(AF_INET,host.c_str(),&addr.sin_addr)!=1)return false;
#endif
  auto& p=state->peers[0];
  p.init(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP),true);
  if(!p.socket)return false;
  if(::connect(p.socket.fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==0)p.connecting=false;
  else if(!wouldBlock()){p.socket.reset();return false;}
  return true;
}
void Transport::send(int idx,const Bytes& body){
  Peer& p=state->peers.at(idx);
  if(!p.socket||p.fail)return;
  if(body.size()>wire::frameLimit||p.output.size()+body.size()+2>backlogLimit){p.fail=true;return;}
  p.output.push_back(uint8_t(body.size()));p.output.push_back(uint8_t(body.size()>>8));
  p.output.append_range(body);p.flush();
}
std::vector<Transport::Packet> Transport::poll(){
  std::vector<Packet> events;
  if(state->listener)for(int i=0;i<maxPeers;i++){
    NativeSocket s=accept(state->listener.fd,nullptr,nullptr);
    if(s==invalidSocket)break;
    auto it=std::ranges::find_if(state->peers,[](auto& p){return !p.socket;});
    if(it==state->peers.end())closeSocket(s);else it->init(s);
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
