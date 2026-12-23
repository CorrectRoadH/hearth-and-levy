#pragma once
#include "wire.hpp"
#include <memory>
namespace battle::rts {
constexpr int gamePort=27770;
class Transport {
 public:
  Transport();
  ~Transport();
  Transport(const Transport&)=delete;
  Transport& operator=(const Transport&)=delete;
  bool listen(int port,bool loopback=false);
  int port()const;
  std::vector<std::string> joinAddresses()const;
  bool dial(const std::string& address);
  void close();
  void drop(int peer);
  void send(int peer,const wire::Bytes&);
  // Something sent earlier still waits for the connection.
  bool busy(int peer)const;
  enum class Status { Connected, Data, Closed };
  struct Packet {int peer;Status status;wire::Bytes data;};
  std::vector<Packet> poll();
 private:
  struct State;
  std::unique_ptr<State> state;
};
} // namespace battle::rts
