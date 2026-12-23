#pragma once
#include "transport.hpp"
#include "town/community.hpp"
#include <filesystem>
#include <optional>

namespace battle::rts {
// Heard by everyone, or only by the towns on the same side.
struct ChatLine {int slot;std::string text;bool allies=false;double time=0;};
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
  void say(std::string text,bool allies=false);
  // Side by side in the running match. An outlaw stands alone.
  bool sameSide(int a,int b)const;
  void command(Command cmd);
  // Carries out what waits for the next turn, so that a match can be saved.
  void settle();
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
  // A guest's connection has yet to take the last view. A host that runs faster than any player
  // could, such as in a test, waits for it so that no view is left out.
  bool crowded()const;
  bool save(const std::filesystem::path& file);
  bool load(const std::filesystem::path& file);
  // The lobby restores a town over several frames. The synchronous load
  // entry point uses the same validation and is useful for headless hosts.
  // A player who is still away can be replaced by the council of the town.
  bool restoreTown(const std::filesystem::path& file,bool replaceMissing=false);
  // Opens the lobby of a saved match. A player who joins under the same
  // name gets the seat, role and side of that match back.
  void await(const Settings& saved,unsigned gone=0);
  bool awaiting()const{return awaited.has_value();}
  bool awaits(int seat)const{return awaited&&awaited->slots[seat].seat==Seat::Human&&settings.slots[seat].seat!=Seat::Human;}
  const Settings* expected()const{return awaited?&*awaited:nullptr;}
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
  double now()const{return clock;}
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
    // Seats whose players left during the match, and those not back for more.
    unsigned gone=0,missing=0;
  };
  std::unique_ptr<Recovery> recovery;
  size_t journalIds=0;
  bool lostHistory=false;
  // The terms at the start, while `settings` follows who comes and goes.
  Settings founding;
  std::optional<Settings> awaited;
  unsigned departed()const;
  void vacate(int seat);
  bool welcomeBack(int peer,const std::string& name);
  void turnAway(int peer,std::string_view why,uint32_t version=wire::protocol);
  bool reached=false;
  void record(Issued&&);
  bool saveTown(const std::filesystem::path&);
  bool canStart(bool settlement);
  bool stageTown(wire::Reader&,bool replaceMissing=false);
  bool stageWorld(std::unique_ptr<Recovery>);
  bool restoreSeats(const Recovery&);
  bool restoreStep(bool all);
  Transport io;
  std::array<int,8> peers;
  std::array<double,8> deadline{},lastChat{};
  Slot profile_;
  double clock=0,accumulated=0;
  int stride=1,gap=1; // ticks that a guest's views cover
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
  void show(int peer);
  unsigned owed=0;  // peers whose connection was too busy for the last view
  std::unique_ptr<Community> community;
  TownView privateView;
  wire::Bytes incoming;
  uint32_t reported=0;  // news that every guest has
  void broadcast(const wire::Writer& message);
  void handle(int id,wire::Reader& reader);
  void removed(int id);
  void turn();
  void line(int source,std::string text,bool allies);
};
} // namespace battle::rts
