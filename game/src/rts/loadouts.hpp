#pragma once
#include "people/character.hpp"
#include "world.hpp"
namespace battle::rts {
people::Loadout loadout(Kind role,Faction faction,int style,Kind target=Kind::Count,bool working=false,bool carrying=false,bool attacking=false);
// Apply visible stock to a managed resident. The activity decides whether
// their hands need to stay free for a tool or a load.
void wear(people::Loadout&,const Object&,Faction,const Arms&,bool draw);
float cycle(people::Action action,float time,float seed);
} // namespace battle::rts
