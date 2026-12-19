#pragma once
#include "rts/rules.hpp"

namespace battle::rts {
enum class Job : uint8_t;
enum class Skill : uint8_t { Husbandry, Construction, Gathering, Mining, Textiles, Smithing, Trade, Fieldcraft, Count };
constexpr int skillCount=int(Skill::Count);
std::string_view name(Skill);
Skill skillFor(Job);

// Practice is earned only on settlement. Inherited ranks count against
// both limits, so a family can never accumulate an unlimited advantage.
struct LifeSkills {
  std::array<uint8_t,skillCount> rank{},inherited{},practice{};
  int total()const;
  bool valid(const SkillRules&)const;
  int level(Job)const;
  int rate(Job)const;
  void learn(Skill,int amount,const SkillRules&);
  void inherit(const LifeSkills& parent,uint32_t roll,const SkillRules&);
  bool operator==(const LifeSkills&)const=default;
};
struct Child {
  int born=0;
  std::array<int,2> parents{};
  LifeSkills skills;
  bool operator==(const Child&)const=default;
};
} // namespace battle::rts
