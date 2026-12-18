// The places that have a name. Each is known for something that grows or lies there and nowhere else
// in such a way: a giant tree, a circle of toadstools, a field of boulders. Nothing is made by hand.
#pragma once
#include <string>
#include <vector>

#include "land/noise.hpp"

namespace game {

enum class Shape {
  around,  // between two distances from the middle
  clump,   // around a point: so many metres to the right and away from the camera at the start
  behind   // up the screen, so that it does not hide the hero
};

struct Feature {
  std::string species;
  int count = 1;
  Shape shape = Shape::around;
  Spot2 spot{};
  double reach = 0;
  double from = 0, to = 0;  // metres
  Spot2 scale{1, 1};
  bool is_fixed = false;  // they stand at even spaces, and nothing may take their place
};

struct Place {
  std::string name, title;
  Spot2 at;
  std::vector<Feature> features;  // set before anything else is planted, in this order
};

extern const std::vector<Place> places;
const Place& placeNamed(std::string_view name);

// How much a spot belongs to the clearing of a place, from 0 to 1. Clearings reach further toward the
// camera, from where trees would cover the place.
double clearingAt(double x, double z);

// Whether something this tall would cover the middle of a place, or stand right on it.
bool hidesPlace(const Spot2& place, double x, double z, double height);

// The places whose features may reach into a square.
std::vector<const Place*> placesNear(const Spot2& corner, double size);

}  // namespace game
