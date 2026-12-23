#pragma once
#include "people/motion.hpp"
#include <initializer_list>

namespace battle {
// Eight bit coverage. One row follows the other without padding.
struct Coverage {
  uint8_t* pixels;
  int width, height;
};
// A filled shape of straight and quadratic edges with exact pixel coverage.
class Outline {
 public:
  void move(Point p);
  void line(Point p);
  void curve(Point control, Point p);
  void close();
  void polygon(std::initializer_list<Point> points);
  void rectangle(float left, float top, float right, float bottom);
  void ellipse(float left, float top, float right, float bottom);
  void transform(float scale, Point offset);
  void bounds(Point& low, Point& high) const;
  bool empty() const { return edges.empty(); }
  void clear();
  // Adds the shape to a picture or cuts it out of one. The part outside of
  // the given area is left out.
  void paint(Coverage picture, int left, int top, int width, int height, bool cut = false) const;

 private:
  struct Edge {
    Point a, b;
  };
  std::vector<Edge> edges;
  Point first{}, last{};
};
}  // namespace battle
