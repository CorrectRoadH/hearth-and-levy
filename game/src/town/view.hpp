#pragma once
#include "community.hpp"
#include "rts/wire.hpp"

namespace battle::rts {
void writeStyle(wire::Writer&,const people::Style&);
people::Style readStyle(wire::Reader&);
void writeLedger(wire::Writer&,const TownView&);
void readLedger(wire::Reader&,TownView&,int tick,int limit,const SkillRules&);
wire::Writer snapshot(const World &, const TownView &, int player);
void receiveView(wire::Reader &, World &, TownView &, int player);
} // namespace battle::rts
