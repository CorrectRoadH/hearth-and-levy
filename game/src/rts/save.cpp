#include "session.hpp"
#include "save_file.hpp"
namespace battle::rts {
using namespace wire;
// A compact solo save contains the initial map and the ordered human inputs.
// Rebuild off to the side and check the digest before replacing a live match.
bool Session::save(const std::filesystem::path& path){
  if(world&&world->managed)return saveTown(path);
  if(online()||!world||world->finished()||world->tick>saves::maxTicks||journal.size()>100000){
    message("Saving is available during local skirmishes.");return false;
  }
  try{
    Writer file(Message::Save);file.settings(settings);
    file.integer(world->tick);file.hash(world->digest());file.integer(uint32_t(journal.size()));
    for(const auto& entry:journal){
      file.integer(entry.tick);file.command(entry.order.cmd);
    }
    saves::write(path,file.data);
    message("Skirmish saved.");return true;
  }catch(...){message("Could not write the skirmish save.");return false;}
}
bool Session::load(const std::filesystem::path& path){
  if(!authority()||restoring()||(online()&&world))return false;
  try{
    auto raw=saves::read(path);
    Reader file(raw);
    if(file.type==Message::TownSave)return stageTown(file)&&restoreStep(true);
    if(online()||(world&&world->managed))return false;
    if(file.type!=Message::Save)throw Error{};
    auto options=file.settings();
    const uint32_t end=file.integer();const uint64_t check=file.hash();
    uint32_t count=file.integer();
    if(end>saves::maxTicks||count>100000||!options.valid())throw Error{};
    std::vector<JournalEntry> actions;
    for(uint32_t i=0;i<count;i++){
      auto tick=file.integer();
      if(tick>=end||(!actions.empty()&&tick<uint32_t(actions.back().tick)))throw Error{};
      actions.push_back({int(tick),{0,file.command()}});
    }
    file.finish();
    auto restored=std::make_unique<World>(options);
    size_t index=0;
    while(uint32_t(restored->tick)<end){
      while(index<actions.size()&&actions[index].tick==restored->tick)restored->apply(0,actions[index++].order.cmd);
      restored->step();
      if(restored->finished())throw Error{};
    }
    if(restored->digest()!=check)throw Error{};
    settings=std::move(options);
    world=std::move(restored);journal=std::move(actions);
    batch.clear();accumulated=alpha=0;speed=1;paused=true;
    message("Restored. Press Space to resume.");return true;
  }catch(...){recovery.reset();message("No compatible save was found.");return false;}
}
} // namespace battle::rts
