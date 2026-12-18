#include "session.hpp"
#include <fstream>
namespace battle::rts {
using namespace wire;
// A compact solo save contains the initial map and the ordered human inputs.
// Rebuild off to the side and check the digest before replacing a live match.
bool Session::save(const std::filesystem::path& path){
  if(online()||!world||world->managed||world->finished()||world->tick>tickRate*3600*6 || journal.size()>100000){
    message("Saving is available during local skirmishes.");return false;
  }
  try{
    Writer file(Message::Save);file.settings(settings);
    file.integer(world->tick);file.hash(world->digest());file.integer(uint32_t(journal.size()));
    for(const auto& entry:journal){
      file.integer(entry.tick);file.command(entry.order.cmd);
    }
    std::filesystem::create_directories(path.parent_path());
    auto temp=path;temp+=".tmp";
    std::ofstream out(temp,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(file.data.data()),std::streamsize(file.data.size()));
    out.close();
    if(!out)throw Error{};
    std::filesystem::rename(temp,path);
    message("Skirmish saved.");return true;
  }catch(...){message("Could not write the skirmish save.");return false;}
}
bool Session::load(const std::filesystem::path& path){
  if(online()||(world&&world->managed))return false;
  try{
    auto size=std::filesystem::file_size(path);
    if(size>48u*1024*1024||size<16)throw Error{};
    Bytes raw(size);
    std::ifstream in(path,std::ios::binary);
    if(!in.read(reinterpret_cast<char*>(raw.data()),std::streamsize(size)))throw Error{};
    Reader file(raw);
    if(file.type!=Message::Save)throw Error{};
    auto options=file.settings();
    const uint32_t end=file.integer();const uint64_t check=file.hash();
    uint32_t count=file.integer();
    if(end>tickRate*3600*6||count>100000||!options.valid())throw Error{};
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
  }catch(...){message("No compatible skirmish save was found.");return false;}
}
} // namespace battle::rts
