#pragma once
#include "rules.hpp"

namespace battle::rts {
enum class Sailing : uint8_t { Fitting, Moored, Outward, Nets, Inward, Count };

// Only motion, a visible rower and the appearance of the hull are public.
// Bookings, fishing grounds and cargo belong to the operating settlement.
struct Skiff {
  static constexpr int timber=24, fitting=7*tickRate, capacity=8, perTown=4;
  static constexpr float beam=1.f;
  int port=0,owner=-1,crew=0;
  Sailing stage=Sailing::Fitting;
  Point p{},prev{},ground{};
  float heading=0,lastHeading=0;
  int cargo=0,trips=0,landed=0;
  bool hold=false;
  bool afloat()const{return stage>=Sailing::Outward;}
  bool rowing()const{return stage==Sailing::Outward||stage==Sailing::Inward;}
  bool idle()const{return !crew&&!hold&&!afloat();}
  // The following route and time data are used only by the host.
  Point berth{},shore{};
  float bow=0;
  int remaining=fitting,next=0,rest=0;
  std::vector<Point> course;
  FieldOrder pending=FieldOrder::Count;
  Point destination{};
  int target=0;
};
struct Shoal {
  int sector=0,caught=0,since=0;
};
} // namespace battle::rts
