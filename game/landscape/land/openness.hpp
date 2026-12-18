// Where trees stand and where the sky is open. Every region spreads its woods in its own way, and
// most follow the lie of the land: hedges along fields, pines in the hollows of the dunes, open
// gullies between wooded spurs. The patterns repeat within a hundred metres or so, which means
// nobody walks far without coming out of the woods or into them.
#pragma once

namespace game {

struct Region;

// Each gives metres into the open, up to a constant that is worked out for each region.
namespace woods {

double glades(double x, double z);
double copses(double x, double z);
double scattered(double x, double z);
double hilltops(double x, double z);
double spurs(double x, double z);
double hollows(double x, double z);
double scarps(double x, double z);
double hedges(double x, double z);

}  // namespace woods

// From 0 under the trees to 1 in the open, for one region.
double openShare(const Region& region, double x, double z);

}  // namespace game
