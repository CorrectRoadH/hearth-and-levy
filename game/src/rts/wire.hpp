#pragma once
#include "world.hpp"

namespace battle::rts::wire {
using Bytes=std::vector<uint8_t>;
constexpr uint32_t protocol=0x4254541a;
constexpr uint32_t frameLimit=64000;
enum class Message : uint8_t { Hello, Lobby, Profile, Chat, Begin, Order, Turn, Pause, Reject, ChatLine, Return, Save, Found, View, Fragment, Notice, TownSave, ClockRequest, ClockBallot };
struct Error {};
class Writer {
 public:
  Bytes data;
  explicit Writer(Message type);
  void byte(int value);
  void small(int value);
  void integer(uint32_t value);
  void hash(uint64_t value);
  void point(Point p);
  void text(std::string_view s);
  void slot(const Slot& p);
  void settings(const Settings& s);
  void canopy(std::span<const CanopyTree> trees);
  void command(const Command& c);
};
class Reader {
 public:
  explicit Reader(std::span<const uint8_t> message);
  Message type;
  uint8_t byte();
  int small();
  uint32_t integer();
  uint64_t hash();
  Point point();
  std::string text(size_t cap=100);
  Slot slot();
  Settings settings();
  std::vector<CanopyTree> canopy();
  Command command();
  std::span<const uint8_t> remaining()const{return bytes.subspan(at);}
  void finish()const{if(at!=bytes.size())throw Error{};}
 private:
  std::span<const uint8_t> bytes;
  size_t at=0;
};
} // namespace battle::rts::wire
