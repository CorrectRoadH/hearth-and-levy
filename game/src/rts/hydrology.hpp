#pragma once
#include "rules.hpp"
#include <optional>
#include <span>

namespace battle::rts {
inline constexpr float waterLevel=-2.85f;
// The same chart is used by pathfinding, fishing, the minimap and the
// renderer. Coordinates are horizontal world metres. A positive depth
// denotes water below the surface, a negative depth denotes dry land.
struct Bridge {
  Point a,b;   // landings on opposite banks
  float width; // full width available to travellers
};
float waterDepth(const Settings&,Point);
float bankDistance(const Settings&,Point); // positive on the dry side
float bankWidth(Point); // distance from the waterline to firm ground
bool navigableWater(const Settings&,Point,float radius=0);
bool landPassage(const Settings&,Point,float radius=0);
bool onBridge(const Settings&,Point);
std::span<const Bridge> bridges(const Settings&);
// The boatshed faces seaward (+Z at heading zero). The quay and boat
// pivots are on the waterline. A berth needs room for both assemblies.
struct Berth {
  Point boat,quay;
  float heading;
};
std::optional<Berth> berth(const Settings&,Point shore,float reach=12.f);
std::optional<Point> mooring(const Settings&,Point shore,float reach=12.f);
class World;
// Keep legal clicks exact and offer a nearby surveyed landing otherwise.
// A wider search from the keep serves the host's town planner.
std::optional<Point> wharfSite(const World&,int player,Point near,float radius=4.f);
// Forward sailing order including the destination. An empty route
// means the endpoints are unsuitable or no channel joins them.
std::vector<Point> waterRoute(const Settings&,Point from,Point to,float radius);
} // namespace battle::rts
