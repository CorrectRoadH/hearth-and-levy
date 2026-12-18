// A river or a road: a smooth curve through a few points that knows how far away it is. Points may carry
// more numbers, such as a height, which then run evenly from one to the next.
#pragma once
#include <limits>
#include <unordered_map>
#include <vector>

#include "land/noise.hpp"

namespace game {

class Course {
 public:
  struct Point {
    double x, z;
    double level = 0, width = 0;  // of the water, for streams
  };
  struct Near {
    double distance = std::numeric_limits<double>::infinity();
    double level = 0, width = 0;
  };

  // Beyond `reach` metres the answer is simply "far away".
  Course(const std::vector<Point>& points, double reach);
  // Metres to the curve, and what its points carry at the nearest spot on it.
  Near near(double x, double z) const;

 private:
  double reach_;
  std::vector<Point> points_;
  std::unordered_map<int, std::vector<uint32_t>> cells_;
};

}  // namespace game
