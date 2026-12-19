#pragma once
#include "rts/world.hpp"
#include <span>

namespace battle::rts {
struct Leadership;
// Local street coordinates. Positive x points out from the town toward
// an opposing approach. Positive z leads toward the gathering places.
struct District {
  explicit District(Point capital)
      : centre(capital),
        forward(!capital.x?Point{0,-1}:Point{capital.x<0?1.f:-1.f,0}),
        side(!capital.x?Point{1,0}:Point{0,capital.z>0?-1.f:1.f}) {}
  Point centre, forward, side;
  Point at(float x,float z) const { return centre + forward*x + side*z; }
  Point local(Point p) const { return {dot(p-centre,forward),dot(p-centre,side)}; }
};
void foundingCamp(World&,int player);
// Local coordinates for the common and its main street. The continuous
// frontage beyond the last bend is laid a plot at a time.
inline constexpr Point common[]{{5.74f,.52f},{4.61f,3.84f},{.83f,5.67f},
  {-2.18f,5.37f},{-5.66f,3.79f},{-5.5f,.92f},{-5.38f,-2.43f},
  {-2.37f,-6.77f},{1.39f,-6.13f},{3.87f,-4.82f},{5.54f,-2.32f},{5.74f,.52f}};
inline constexpr Point marketCorner{-10.64f,-.51f};
struct Parcel {
  Point p,front;
  std::span<const Point> street;
  float order=0;
};
std::vector<Parcel> parcels(Kind,uint32_t seed,bool established=false);
Parcel address(const World&,const Object&);
Parcel frontierAddress(Point,Kind);
struct TownPlot {
  Point p;
  float score;
  bool generous;
};
std::array<TownPlot,512> plots(const World&,int player,Kind,Point origin,const Leadership&);
float streetFacing(const World&,const Object&);
// The simulation keeps deposits off these public caravan routes. The
// terrain painter uses the very same centre lines, even through fog.
struct Lane {
  Point a,b;
  float width;
  uint8_t wear=0;
  Point closest(Point p) const {
    Point d=b-a;
    return a+d*std::clamp(dot(p-a,d)/std::max(1.e-5f,d.sq()),0.f,1.f);
  }
  float gap2(Point p) const {return (p-closest(p)).sq();}
};
constexpr float streetWidth(Kind k) {
  return k==Kind::Town?1.43f:k==Kind::Market?1.27f:residence(k)?.88f:
    k==Kind::Farm||k==Kind::Pasture?.94f:1.04f;
}
inline constexpr float maxStreetMetres=44.f;
inline constexpr std::array<uint8_t,4> trafficBands{0,8,32,96};
inline int wearGrade(const Object& b){
  return (b.traffic>=trafficBands[1])+(b.traffic>=trafficBands[2])+(b.traffic>=trafficBands[3]);
}
bool seenStreet(const Object&,const Vision&,int player);
std::vector<Lane> highways(const Settings&);
void hinterland(World&);
} // namespace battle::rts
