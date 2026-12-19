#include "ledger.hpp"
#include <numeric>

namespace battle::rts {
std::string_view name(Skill skill){
  constexpr std::array titles{"Husbandry","Construction","Gathering","Mining","Textiles","Smithing","Trade","Fieldcraft"};
  return titles[int(skill)];
}
Skill skillFor(Job job){
  switch(job){
    case Job::Sow:case Job::Cook:case Job::Shepherd:case Job::Food:return Skill::Husbandry;
    case Job::Build:return Skill::Construction;
    case Job::Timber:return Skill::Gathering;
    case Job::Ore:case Job::Stone:return Skill::Mining;
    case Job::Tan:case Job::Weave:case Job::Tailor:return Skill::Textiles;
    case Job::Smith:return Skill::Smithing;
    case Job::Trade:return Skill::Trade;
    case Job::Fish:case Job::Watch:case Job::Archer:case Job::Explore:return Skill::Fieldcraft;
    default:return Skill::Count;
  }
}
int LifeSkills::total()const{return std::accumulate(rank.begin(),rank.end(),0);}
bool LifeSkills::valid(const SkillRules& policy)const{
  if(total()>policy.total||std::accumulate(inherited.begin(),inherited.end(),0)>2)return false;
  for(int i=0;i<skillCount;i++)if(inherited[i]>rank[i]||rank[i]>policy.perSkill||practice[i]>=100)return false;
  return true;
}
int LifeSkills::level(Job job)const{
  Skill skill=skillFor(job);
  return skill==Skill::Count?0:rank[int(skill)];
}
int LifeSkills::rate(Job job)const{return 100+7*level(job);}
void LifeSkills::learn(Skill skill,int amount,const SkillRules& policy){
  if(skill>=Skill::Count||amount<=0||total()>=policy.total)return;
  int i=int(skill);
  if(rank[i]>=policy.perSkill)return;
  int xp=practice[i]+std::min(100,amount);
  if(xp>=100){
    ++rank[i];xp-=100;
    if(total()>=policy.total){practice.fill(0);return;}
    if(rank[i]==policy.perSkill)xp=0;
  }
  practice[i]=uint8_t(xp);
}
void LifeSkills::inherit(const LifeSkills& parent,uint32_t roll,const SkillRules& policy){
  if(int(roll%100)>=policy.chance||total()>=policy.total||std::accumulate(inherited.begin(),inherited.end(),0)>=2)return;
  int best=-1;
  for(unsigned n=0;n<skillCount;n++){
    int i=int((roll/100+n)%skillCount);
    if(!parent.rank[i]||rank[i]>=policy.perSkill)continue;
    if(best<0||parent.rank[i]>parent.rank[best])best=i;
  }
  if(best>=0){++rank[best];++inherited[best];}
}
} // namespace battle::rts
