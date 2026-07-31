#ifndef CUBE_HPP
#define CUBE_HPP

#include <GL/freeglut.h>
#include <cmath>
#include <istream>
#include <ostream>
#include <string_view>

struct Cube {
  static constexpr std::string_view name = "cube";

  float size;

  void draw() const {
    glutSolidCube(size);
  }

  float bounding_radius() const {
    return size * std::sqrt(3.0f) / 2.0f;
  }

  void serialize(std::ostream& os) const {
    os << size;
  }

  static Cube deserialize(std::istream& is) {
    Cube d;
    is >> d.size;
    return d;
  }
};

#endif
