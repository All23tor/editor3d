#ifndef TORUS_HPP
#define TORUS_HPP

#include <GL/freeglut.h>
#include <istream>
#include <ostream>
#include <string_view>

struct Torus {
  static constexpr std::string_view name = "torus";

  float inner_radius;
  float outer_radius;
  int sides;
  int rings;

  void draw() const {
    glutSolidTorus(inner_radius, outer_radius, sides, rings);
  }

  float bounding_radius() const {
    return inner_radius + outer_radius;
  }

  void serialize(std::ostream& os) const {
    os << inner_radius << ' ' << outer_radius << ' ' << sides << ' ' << rings;
  }

  static Torus deserialize(std::istream& is) {
    Torus t;
    is >> t.inner_radius >> t.outer_radius >> t.sides >> t.rings;
    return t;
  }
};

#endif
