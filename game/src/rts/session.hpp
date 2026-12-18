#pragma once
#include "transport.hpp"
#include "town/community.hpp"
#include <filesystem>

namespace battle::rts {
struct ChatLine {int slot;std::string text;};
enum class Mode { Local, Host, Connecting, Guest };

class Session {
 public:
  Session();
  bool host(int port=gamePort,bool loopback=false);
  bool join(std::string address,std::string player,Faction faction);
  void leave(std::string reason={});
  bool start(bool settlement=true);
  const TownView* ledger()const{
    if(!world||!world->managed)return nullptr;
    return community?&community->view(local):&privateView;
  }
  void lobby();
  void ready(Slot profile);
  void changed();
  void say(std::string text);
  void command(Command cmd);
  void pause(bool value);
  void update(double seconds);
  bool save(const std::filesystem::path& file);
  bool load(const std::filesystem::path& file);
  bool authority() const{return mode==Mode::Local||mode==Mode::Host;}
  bool online() const{return mode!=Mode::Local;}
  int port() const{return io.port();}
  void message(std::string text);
  std::string status;
  float notice=0;
  Settings settings;
  std::unique_ptr<World> world;
  std::deque<ChatLine> chat;
  Mode mode=Mode::Local;
  int local=0;
  bool paused=false;
  float speed=1,alpha=0;
  uint32_t verified=0;
 private:
  struct JournalEntry{int tick;Issued order;};
  std::vector<JournalEntry> journal;
  Transport io;
  std::array<int,8> peers;
  std::array<double,8> deadline{},lastChat{};
  Slot profile_;
  double clock=0,accumulated=0;
  int leavers=0;
  std::vector<Issued> batch;
  void begin(bool settlement);
  void publish();
  std::unique_ptr<Community> community;
  TownView privateView;
  wire::Bytes incoming;
  void broadcast(const wire::Writer& message);
  void handle(int id,wire::Reader& reader);
  void removed(int id);
  void turn();
  void line(int source,std::string text);
};
} // namespace battle::rts
