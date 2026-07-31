#ifndef TEAPOT_HPP
#define TEAPOT_HPP

#include <GL/freeglut.h>
#include <istream>
#include <ostream>
#include <string_view>

struct Teapot {
  static constexpr std::string_view name = "teapot";

  float size;

  void draw() const {
    glutSolidTeapot(size);
  }

  float bounding_radius() const {
    return size;
  }

  void serialize(std::ostream& os) const {
    os << size;
  }

  static Teapot deserialize(std::istream& is) {
    Teapot teapot;
    is >> teapot.size;
    return teapot;
  }
};

#endif
