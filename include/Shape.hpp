#ifndef SHAPE_HPP
#define SHAPE_HPP

#include "MatrixUtils.hpp"
#include "Drawable/Drawable.hpp"
#include "Drawable/Sphere.hpp"
#include "Drawable/Cube.hpp"
#include "Drawable/Torus.hpp"
#include "Drawable/Teapot.hpp"
#include "Drawable/Mesh.hpp"

#include <cmath>
#include <optional>

struct Shape {
  StaticDrawable<Sphere, Cube, Torus, Teapot, Mesh> d;

  struct {
    unsigned char r;
    unsigned char g;
    unsigned char b;
  } color;

  Matrix4 matrix = Matrix4::identity();

  void draw() const {
    MatrixGuard _guard;
    glMultMatrixf(matrix.ptr());
    glColor3ub(color.r, color.g, color.b);
    d.draw();
  }

  void draw_selected() const {
    MatrixGuard _guard;
    glMultMatrixf(matrix.ptr());

    glColor3ub(255, 255, 255);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glLineWidth(3.0f);
    d.draw();
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
  }

  void draw_pick(unsigned char pr, unsigned char pg, unsigned char pb) const {
    MatrixGuard _guard;
    glMultMatrixf(matrix.ptr());
    glColor3ub(pr, pg, pb);
    d.draw();
  }

  // Radio del objeto en espacio mundo = radio local (del drawable) por la mayor
  // escala de eje: la norma máxima de las columnas de la matriz (col = eje local).
  float world_radius() const {
    float scale = 0.f;
    for (int col = 0; col < 3; ++col) {
      float n = std::sqrt(
        matrix(col, 0) * matrix(col, 0) +
        matrix(col, 1) * matrix(col, 1) +
        matrix(col, 2) * matrix(col, 2));
      if (n > scale)
        scale = n;
    }
    return d.bounding_radius() * scale;
  }

  void scale(float sx, float sy, float sz) {
    matrix *= Matrix4::scale(sx, sy, sz);
  }

  void translate(float tx, float ty, float tz) {
    matrix *= Matrix4::translation(tx, ty, tz);
  }

  void translate_world(float tx, float ty, float tz) {
    matrix = Matrix4::translation(tx, ty, tz) * matrix;
  }

  void rotate_x(float angle) {
    matrix *= Matrix4::rotation_x(angle);
  }

  void rotate_y(float angle) {
    matrix *= Matrix4::rotation_y(angle);
  }

  void rotate_z(float angle) {
    matrix *= Matrix4::rotation_z(angle);
  }

  void rotate_world_x(float angle) {
    rotate_world(Matrix4::rotation_x(angle));
  }

  void rotate_world_y(float angle) {
    rotate_world(Matrix4::rotation_y(angle));
  }

  void rotate_world_z(float angle) {
    rotate_world(Matrix4::rotation_z(angle));
  }

  // Conjugación T(P)·R·T(-P)·M: rota alrededor del centro del objeto en espacio
  // mundo, en vez de alrededor del origen del mundo (que sería R·M a secas).
  // P es la traslación actual de la matriz.
  void rotate_world(const Matrix4& r) {
    const float tx = matrix(3, 0);
    const float ty = matrix(3, 1);
    const float tz = matrix(3, 2);

    matrix = Matrix4::translation(tx, ty, tz) * r *
             Matrix4::translation(-tx, -ty, -tz) * matrix;
  }

  void serialize(std::ostream& os) const {
    d.serialize(os);

    unsigned r = color.r, g = color.g, b = color.b;
    os << ' ' << r << ' ' << g << ' ' << b;

    for (float v : matrix)
      os << ' ' << v;
  }

  static std::optional<Shape> deserialize_from_drawable(std::istream& is) {
    std::optional<decltype(d)> drawable;
    try {
      drawable = decltype(d)::deserialize(is);
    } catch (...) {
      return std::nullopt;
    }
    if (!drawable)
      return std::nullopt;

    Shape shape = {std::move(*drawable)};
    shape.color = {255, 255, 255};
    return shape;
  }

  static std::optional<Shape> deserialize(std::istream& is) {
    std::optional<decltype(d)> drawable;
    try {
      drawable = decltype(d)::deserialize(is);
    } catch (...) {
      return std::nullopt;
    }
    if (!drawable)
      return std::nullopt;

    Shape shape = {std::move(*drawable)};

    unsigned r, g, b;
    is >> r >> g >> b;
    shape.color.r = r, shape.color.g = g, shape.color.b = b;

    for (float& v : shape.matrix)
      is >> v;

    return shape;
  }
};

#endif
