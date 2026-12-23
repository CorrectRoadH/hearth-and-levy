#pragma once
// The few differences between Windows and POSIX sockets.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <fstream>
#endif
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace battle::net {
#ifdef _WIN32
using Handle = SOCKET;
using Length = int;
constexpr Handle nowhere = INVALID_SOCKET;
constexpr int sendFlags = 0;
class Library {
 public:
  Library() {
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data))
      throw std::runtime_error("Could not initialise Windows sockets.");
  }
  ~Library() { WSACleanup(); }
};
inline void shut(Handle h) { closesocket(h); }
inline bool detach(Handle h) {
  u_long on = 1;
  return ioctlsocket(h, FIONBIO, &on) == 0;
}
inline bool wouldWait() { return WSAGetLastError() == WSAEWOULDBLOCK; }
inline bool dialling() { return wouldWait(); }
inline int ready(Handle h, short& result) {
  WSAPOLLFD p{h, POLLWRNORM, 0};
  const int n = WSAPoll(&p, 1, 0);
  result = p.revents;
  return n;
}
#else
using Handle = int;
using Length = socklen_t;
constexpr Handle nowhere = -1;
constexpr int sendFlags = MSG_NOSIGNAL;
struct Library {};
inline void shut(Handle h) { close(h); }
inline bool detach(Handle h) {
  fcntl(h, F_SETFD, FD_CLOEXEC);
  return fcntl(h, F_SETFL, fcntl(h, F_GETFL, 0) | O_NONBLOCK) == 0;
}
inline bool wouldWait() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
inline bool dialling() { return errno == EINPROGRESS; }
inline int ready(Handle h, short& result) {
  pollfd p{h, POLLOUT, 0};
  const int n = poll(&p, 1, 0);
  result = p.revents;
  return n;
}
#endif
template <class T>
bool option(Handle h, int level, int name, const T& value) {
  return setsockopt(h, level, name, reinterpret_cast<const char*>(&value), sizeof(value)) == 0;
}
// Asks a silent connection now and then whether the other computer is still there. It has about 15 seconds.
inline void probe(Handle h) {
  option(h, SOL_SOCKET, SO_KEEPALIVE, 1);
  option(h, IPPROTO_TCP, TCP_KEEPIDLE, 5);
  option(h, IPPROTO_TCP, TCP_KEEPINTVL, 2);
  option(h, IPPROTO_TCP, TCP_KEEPCNT, 5);
}
// Two games on one computer must not share a listener.
inline void claimPort(Handle h) {
  const int on = 1;
#ifdef _WIN32
  option(h, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, on);
#else
  // Linux refuses a second listener anyway. This only skips the pause that
  // follows a finished match.
  option(h, SOL_SOCKET, SO_REUSEADDR, on);
#endif
}
// IPv4 addresses of this computer. Those with a route to a wider network
// come before the ones of virtual adapters.
inline std::vector<std::string> addresses() {
  std::vector<std::string> routed, local;
  const auto add = [&](const sockaddr* address, bool gateway) {
    char text[INET_ADDRSTRLEN]{};
    if (address && address->sa_family == AF_INET &&
        inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in*>(address)->sin_addr, text, sizeof(text)) &&
        !std::string_view(text).starts_with("169.254."))
      (gateway ? routed : local).emplace_back(text);
  };
#ifdef _WIN32
  ULONG size = 16384;
  std::vector<uint8_t> buffer(size);
  for (int attempt = 0; attempt < 3; attempt++) {
    auto* list = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    const auto status = GetAdaptersAddresses(
        AF_INET,
        GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS, nullptr,
        list, &size);
    if (status == ERROR_BUFFER_OVERFLOW) {
      buffer.resize(size);
      continue;
    }
    if (status != NO_ERROR)
      break;
    for (auto* a = list; a; a = a->Next)
      if (a->OperStatus == IfOperStatusUp && a->IfType != IF_TYPE_SOFTWARE_LOOPBACK)
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next)
          add(u->Address.lpSockaddr, a->FirstGatewayAddress != nullptr);
    break;
  }
#else
  std::vector<std::string> gateways;
  std::ifstream routes("/proc/net/route");
  for (std::string line; std::getline(routes, line);) {
    const auto tab = line.find('\t');
    if (tab != std::string::npos && line.compare(tab, 10, "\t00000000\t") == 0)
      gateways.push_back(line.substr(0, tab));
  }
  ifaddrs* list = nullptr;
  if (getifaddrs(&list) == 0) {
    for (auto* a = list; a; a = a->ifa_next)
      if ((a->ifa_flags & IFF_UP) && !(a->ifa_flags & IFF_LOOPBACK))
        add(a->ifa_addr, std::ranges::find(gateways, a->ifa_name) != gateways.end());
    freeifaddrs(list);
  }
#endif
  routed.insert(routed.end(), local.begin(), local.end());
  return routed;
}
}  // namespace battle::net
