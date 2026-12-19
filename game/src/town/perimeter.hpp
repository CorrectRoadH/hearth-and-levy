#pragma once
#include "layout.hpp"
#include "ledger.hpp"

namespace battle::rts {
// Positions and bearings on the survey are local to the keep. The plan
// is never a collision object or a source of vision. Only paid works
// are placed into the world, one contiguous stretch at a time.
struct Perimeter {
  Proposal entrance;
  std::array<std::vector<Proposal>,2> wing;
  std::array<size_t,2> core{};
  std::vector<Lane> runs,approaches;
  float west=0,outer=0,north=0,south=0;
  bool clear(Point local,float radius,float setback=0)const;
  Proposal place(const District&,const Proposal&)const;
  bool borough(Point p)const{return p.x<west;}
};
const Perimeter& perimeter(const Settings&);
bool districtAllowed(const World&,int player,Kind,Point);
bool extendBorough(const World&,int player);
struct CurtainProgress {
  int complete=0,funded=0,total=0,gates=0;
  bool extension=false,manual=false;
};
CurtainProgress curtainProgress(const World&,int player);
} // namespace battle::rts
