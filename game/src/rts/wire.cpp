#include "wire.hpp"
#include <bit>
namespace battle::rts::wire {
std::optional<uint32_t> otherVersion(std::span<const uint8_t> message){
  uint32_t head=0;
  if(message.size()<=sizeof(head))return {};
  for(size_t i=0;i<sizeof(head);++i)head|=uint32_t(message[i])<<(8*i);
  if(head==protocol||(head^protocol)>>8)return {};
  return head;
}
Writer::Writer(Message type,uint32_t version){integer(version);byte(int(type));}
void Writer::byte(int value){data.push_back(uint8_t(value));}
void Writer::small(int value){byte(value);byte(value>>8);}
void Writer::integer(uint32_t v){small(v&65535);small(v>>16);}
void Writer::hash(uint64_t v){integer(uint32_t(v));integer(uint32_t(v>>32));}
void Writer::point(Point p){integer(std::bit_cast<uint32_t>(p.x));integer(std::bit_cast<uint32_t>(p.z));}
void Writer::text(std::string_view s){
  if(s.size()>255)throw Error{};
  byte(int(s.size()));data.insert(data.end(),s.begin(),s.end());
}
void Writer::slot(const Slot& p){
  byte(int(p.seat));byte(int(p.faction));byte(p.team);text(p.name);byte(int(p.ready)|(p.hero?2:0));
}
void Writer::settings(const Settings& s){
  for(auto& p:s.slots)slot(p);
  byte(int(s.map));integer(s.seed);byte(s.limit);byte(s.fog);byte(s.rich);byte(s.muster);
  byte(s.skills.total);byte(s.skills.perSkill);byte(s.skills.chance);
}
// Sent once at founding, including after a save replay. Never send current
// supplies, harvesting, ownership, roads or structures through this channel.
void Writer::canopy(std::span<const CanopyTree> trees){
  if(data.size()+2+trees.size()*11>frameLimit)throw Error{};
  small(int(trees.size()));
  for(const auto& tree:trees){
    small(tree.id);point(tree.p);byte(tree.young);
  }
}
std::vector<CanopyTree> Reader::canopy(){
  const int count=small();
  if(size_t(count)*11>remaining().size())throw Error{};
  std::vector<CanopyTree> trees;
  trees.reserve(count);
  int previous=0;
  for(int i=0;i<count;++i){
    const int id=small();
    const auto p=point();
    const int young=byte();
    if(id<=previous||id>=maxObjects||young>1)throw Error{};
    trees.push_back({id,p,young!=0});
    previous=id;
  }
  return trees;
}
void Writer::command(const Command& c){
  byte(int(c.verb));small(c.value);small(c.target);point(c.p);byte(c.append);
  byte(int(c.ids.size()));
  for(int id:c.ids)small(id);
  if(c.verb==Verb::WallLine)point(c.end);
  if(c.verb==Verb::Offer||c.verb==Verb::Relations||c.verb==Verb::Ordnance||c.verb==Verb::Allocate||c.verb==Verb::Counter)small(c.rate);
  if(c.verb==Verb::SwapGarment||c.verb==Verb::Household||c.verb==Verb::War||c.verb==Verb::Errand||c.verb==Verb::Leadership||c.verb==Verb::Counter)integer(c.serial);
  if(c.verb==Verb::Commission||(c.verb==Verb::Counter&&c.value==int(CounterAction::Commission))){
    byte(int(c.style.tier));byte(int(c.style.pattern));byte(int(c.style.dye));byte(c.style.cut);byte(int(c.style.fit));
  }
}
Reader::Reader(std::span<const uint8_t> message):bytes(message){
  if(integer()!=protocol)throw Error{};
  type=Message(byte());
}
uint8_t Reader::byte(){if(at>=bytes.size())throw Error{};return bytes[at++];}
int Reader::small(){int lo=byte();return lo|(int(byte())<<8);}
uint32_t Reader::integer(){uint32_t lo=small();return lo|(uint32_t(small())<<16);}
uint64_t Reader::hash(){uint64_t lo=integer();return lo|(uint64_t(integer())<<32);}
Point Reader::point(){
  Point p{std::bit_cast<float>(integer()),std::bit_cast<float>(integer())};
  if(!std::isfinite(p.x)||!std::isfinite(p.z)||std::abs(p.x)>edge||std::abs(p.z)>edge)throw Error{};
  return p;
}
std::string Reader::text(size_t cap){
  auto len=byte();
  if(len>cap||at+len>bytes.size())throw Error{};
  std::string s;
  for(int i=0;i<len;i++){
    auto c=byte();if(c<32||c>126)throw Error{};s.push_back(char(c));
  }
  return s;
}
Slot Reader::slot(){
  Slot p{Seat(byte()),Faction(byte()),int(byte()),text(18)};
  const auto flags=byte();
  p.ready=flags&1;
  p.hero=flags&2;
  if(flags>3||(p.hero&&p.seat!=Seat::Human))throw Error{};
  if(p.seat>=Seat::Count||!p.validFaction()||p.team>=players)throw Error{};
  return p;
}
Settings Reader::settings(){
  Settings s;
  for(auto& p:s.slots)p=slot();
  s.map=Map(byte());s.seed=integer();s.limit=byte();s.fog=byte()!=0;s.rich=byte()!=0;
  auto muster=byte();
  if(muster>1||(muster&&s.map!=Map::Frontier))throw Error{};
  s.muster=muster!=0;
  s.skills={byte(),byte(),byte()};
  if(!s.skills.valid()||s.map>=Map::Count||s.slots[0].seat!=Seat::Human||(s.limit!=80&&s.limit!=120&&s.limit!=200))throw Error{};
  return s;
}
Command Reader::command(){
  Command c;
  c.verb=Verb(byte());c.value=small();c.target=small();c.p=point();c.append=byte()!=0;
  auto n=byte();
  if(n>maxSelection||c.verb>Verb::Hero||
     (c.verb==Verb::Hero&&c.value>=int(HeroOrder::Count))||
     (c.verb==Verb::Justice&&c.value>=int(Justice::Count))||
     (c.verb==Verb::Relations&&c.value>=int(Relations::Count))||
     (c.verb==Verb::Fishery&&c.value>=int(Fishery::Count))||
     (c.verb==Verb::Ordnance&&c.value>=int(Ordnance::Count))||
     (c.verb==Verb::Counter&&c.value>=int(CounterAction::Count))||
     (c.verb==Verb::FieldOrder&&c.value>=int(FieldOrder::Count)))throw Error{};
  c.ids.reserve(n);for(int i=0;i<n;i++)c.ids.push_back(small());
  if(c.verb==Verb::WallLine)c.end=point();
  if(c.verb==Verb::Offer||c.verb==Verb::Relations||c.verb==Verb::Ordnance||c.verb==Verb::Allocate||c.verb==Verb::Counter)c.rate=small();
  if(c.verb==Verb::SwapGarment||c.verb==Verb::Household||c.verb==Verb::War||c.verb==Verb::Errand||c.verb==Verb::Leadership||c.verb==Verb::Counter){auto serial=integer();if(serial>1000000000)throw Error{};c.serial=int(serial);}
  if(c.verb==Verb::Commission||(c.verb==Verb::Counter&&c.value==int(CounterAction::Commission))){
    c.style={people::Quality(byte()),people::Pattern(byte()),people::Dye(byte()),byte(),people::Body(byte())};
  }
  return c;
}
} // namespace battle::rts::wire
