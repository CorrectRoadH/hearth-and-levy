#pragma once

#include "rts/hydrology.hpp"
#include "terrain.hpp"

namespace battle::rts {
// heightAt is the uncut land. Keep the chart, cursor and orbit camera on
// the same sloping banks and waterline used by the rendered terrain.
inline float mapSurface(const Settings& config,Point p){
  if(config.map==Map::Estuary&&!onBridge(config,p)){
    float bank=bankDistance(config,p);
    if(bank<=0.f)return waterLevel;
    if(bank<12.f&&bank<bankWidth(p))return waterLevel-waterDepth(config,p);
  }
  return heightAt(p.x,p.z);
}
} // namespace battle::rts
