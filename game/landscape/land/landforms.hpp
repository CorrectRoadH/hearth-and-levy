// The lie of the land, one form for every region. Each is the height in metres above (or below)
// the usual level of its region, and is recognisable within one screen.
#pragma once
#include "land/noise.hpp"

namespace game {

// Where a spot lies in the pattern of its region. Woods follow the same patterns, see openness.hpp.
Cell dellAt(double x, double z);
double gullyAt(double x, double z);
double duneAt(double x, double z);
double scarpAt(double x, double z);
inline constexpr double scarp = 0.8;  // share of a hill that climbs gently, before the scarp falls away

namespace landform {

double swells(double x, double z);      // low swells left by the ice around the lake
double plain(double x, double z);       // an old flood plain, flat and deep in good soil
double pits(double x, double z);        // every old tree that fell left a pit and a mound beside it
double dells(double x, double z);       // steep round hills with narrow dells between them
double gullies(double x, double z);     // a slope cut by deep gullies that all run the same way
double crags(double x, double z);       // bands of bare rock with ledges between them
double knolls(double x, double z);      // a level moor dotted with round knolls that the ice left behind
double bog(double x, double z);         // tussocks and pools, all within a step of the water
double dunes(double x, double z);       // crests in rows along the shore
double steps(double x, double z);       // limestone in level beds that wear into steps
double cracks(double x, double z);      // dried-out ground, torn open by cracks
double whalebacks(double x, double z);  // long whalebacks, side by side, all pointing down the valley
double downs(double x, double z);       // smooth chalk downs: long even slopes and dry valleys

}  // namespace landform
}  // namespace game
