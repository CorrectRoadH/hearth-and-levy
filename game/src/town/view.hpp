#pragma once
#include "community.hpp"
#include "rts/wire.hpp"

namespace battle::rts {
wire::Writer snapshot(const World &, const TownView &, int player);
void receiveView(wire::Reader &, World &, TownView &, int player);
} // namespace battle::rts
