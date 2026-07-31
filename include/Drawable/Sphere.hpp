#ifndef SPHERE_HPP
#define SPHERE_HPP

#include <GL/freeglut.h>
#include <istream>
#include <ostream>
#include <string_view>

struct Sphere {
  static constexpr std::string_view name = "sphere";

  float radius;
  int slices;
  int stacks;

  void draw() const {
    glutSolidSphere(radius, slices, stacks);
  }

  float bounding_radius() const {
    return radius;
  }

  void serialize(std::ostream& os) const {
    os << radius << ' ' << slices << ' ' << stacks;
  }

  static Sphere deserialize(std::istream& is) {
    Sphere d;
    is >> d.radius >> d.slices >> d.stacks;
    return d;
  }
};

#endif
