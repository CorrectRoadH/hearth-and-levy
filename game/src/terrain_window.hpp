#pragma once
#include "rts/extent.hpp"
#include <iso/iso.h>
#include <algorithm>
#include <bitset>
#include <cmath>

namespace battle {
// The physical world belongs to the simulation. Only the 8 x 8 tiles
// surrounding the observer need GPU textures and ray tracing geometry.
struct TerrainWindow {
  static constexpr int metres=ISO_CHUNK_METRES, width=ISO_WINDOW_CHUNKS;
  static constexpr int half=int(rts::edge/metres)+1, side=2*half, total=side*side;
  static_assert(side>=width&&int(rts::edge)%metres==0&&width%2==0);
  using Tiles=std::bitset<total>;
  int left=-width/2,back=-width/2;
  Tiles live,arrivals;

  TerrainWindow(){focus(0,0);}
  static constexpr int column(int key){return key%side-half;}
  static constexpr int row(int key){return key/side-half;}
  static int tile(float x,float z){
    auto offset=[](float v){return std::clamp(int(std::floor(v/metres))+half,0,side-1);};
    return offset(z)*side+offset(x);
  }
  static int origin(float point,int prior){
    // A narrow dead band prevents an expensive strip swap when standing
    // or turning near the boundary between two camera windows.
    float centre=point/metres;
    if(std::abs(centre-(prior+width/2))<.65f)return prior;
    return std::clamp(int(std::round(centre))-width/2,-half,half-width);
  }
  void focus(float x,float z){
    int i=origin(x,left),j=origin(z,back);
    if(i==left&&j==back&&live.any())return;
    left=i;back=j;
    Tiles next;
    for(int n=0;n<width;++n)for(int m=0;m<width;++m)
      next.set((back+half+n)*side+left+half+m);
    arrivals=(arrivals|~live)&next;
    live=next;
  }
};
} // namespace battle
