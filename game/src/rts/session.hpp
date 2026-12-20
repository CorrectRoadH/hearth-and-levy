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
  bool startFromLobby();
  const TownView* ledger()const{
    if(!world||!world->managed)return nullptr;
    return community?&community->view(local):&privateView;
  }
  int viewer()const{return ledger()&&ledger()->hero.outlaw?players+local:local;}
  void lobby();
  void ready(Slot profile);
  void changed();
  void say(std::string text);
  void command(Command cmd);
  void pause(bool value);
  bool rate(float value);
  void cycleRate(int direction=1);
  // Time votes run in wall time, including while the simulation is paused.
  struct Ballot {
    uint32_t serial=0;
    int proposer=-1, voters=0, yes=0;
    double deadline=0;
    bool pending() const {return proposer>=0;}
    bool needs(int seat) const {return ((voters&~yes)&(1<<seat))!=0;}
  } ballot;
  int secondsLeft()const{return std::max(0,int(std::ceil(ballot.deadline-clock)));}
  void requestNormal();
  void voteNormal(bool approve);
  static constexpr std::array<float,4> speeds{.5f,1.f,2.f,4.f};
  void update(double seconds);
  bool save(const std::filesystem::path& file);
  bool load(const std::filesystem::path& file);
  // The lobby restores a town over several frames. The synchronous load
  // entry point uses the same validation and is useful for headless hosts.
  bool restoreTown(const std::filesystem::path& file);
  bool restoring()const{return recovery!=nullptr;}
  bool mustering()const{return recovery&&recovery->fresh;}
  int restorePercent()const;
  void cancelRestore();
  bool authority() const{return mode==Mode::Local||mode==Mode::Host;}
  bool online() const{return mode!=Mode::Local;}
  int port() const{return io.port();}
  std::vector<std::string> joinAddresses() const{return io.joinAddresses();}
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
  static constexpr size_t orderLimit=500000;
  static constexpr size_t idLimit=8u*1024*1024;
  struct Recovery {
    Settings settings;
    std::unique_ptr<World> world;
    std::unique_ptr<Community> community;
    std::vector<JournalEntry> actions;
    size_t next=0,ids=0;
    Community::MusterOpening opening;
    int end=0;
    uint64_t check=0;
    bool hosted=false,fresh=false;
  };
  std::unique_ptr<Recovery> recovery;
  size_t journalIds=0;
  bool lostHistory=false;
  void record(Issued&&);
  bool saveTown(const std::filesystem::path&);
  bool canStart(bool settlement);
  bool stageTown(wire::Reader&);
  bool stageWorld(std::unique_ptr<Recovery>);
  bool restoreSeats(const Recovery&);
  bool restoreStep(bool all);
  Transport io;
  std::array<int,8> peers;
  std::array<double,8> deadline{},lastChat{};
  Slot profile_;
  double clock=0,accumulated=0;
  uint32_t nextBallot=0;
  std::array<double,players> canPropose{};
  void cast(int seat,uint32_t serial,bool yes);
  void sendBallot(int outcome=0);
  void readBallot(wire::Reader&);
  void resetBallot(){ballot={};canPropose.fill(0);}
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
