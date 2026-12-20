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

// Invert Screen::project along the slanted camera ray. A fixed number of
// height corrections leaves the cursor metres off target on a long slope.
inline Point groundOnRay(const Settings* map, Point plane, Point towardEye, float focusY){
  auto difference=[&](float t){
    const Point p=plane+towardEye*t;
    const float floor=map?mapSurface(*map,p):heightAt(p.x,p.z);
    return (floor-focusY)*1.41421356f-t;
  };
  float t=0.f,residual=difference(t);
  for(int i=0;i<8;++i){
    if(std::abs(residual)<.0005f)return plane+towardEye*t;
    const float next=t+residual,other=difference(next);
    const float scale=residual/(residual-other);
    t+=residual*(std::isfinite(scale)?std::clamp(scale,.42f,3.75f):1.f);
    residual=difference(t);
  }
  // Steep banks and tidal flats can straddle the water plane. Walk down
  // the ray from above, then bisect the first bracket at ground level.
  float top=64,low=-64;
  for(int i=0;i<18;++i){
    const float mid=(top+low)*.5f;
    if(difference(mid)>0)low=mid;
    else top=mid;
  }
  return plane+towardEye*((top+low)*.5f);
}
} // namespace battle::rts
