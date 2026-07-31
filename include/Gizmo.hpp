#ifndef GIZMO_HPP
#define GIZMO_HPP

#include "MatrixUtils.hpp"

#include <GL/freeglut_std.h>
#include <cmath>

namespace Gizmo {
  constexpr int axis_none = 0;
  constexpr int axis_x = 1;
  constexpr int axis_y = 2;
  constexpr int axis_z = 3;

  constexpr int rotation_x = 4;
  constexpr int rotation_y = 5;
  constexpr int rotation_z = 6;

  static constexpr double pi = 3.14159265358979323846;

  static GLUquadric* quadric() {
    static GLUquadric* q = [] {
      GLUquadric* quad = gluNewQuadric();
      gluQuadricNormals(quad, GLU_SMOOTH);
      return quad;
    }();
    return q;
  }

  static void translate_to(const Matrix4& matrix) {
    glTranslatef(matrix(3, 0), matrix(3, 1), matrix(3, 2));
  }

  // n es el eje de rotación (normal del plano del arco); u1 y u2 son una base
  // ortonormal del plano, orientada con la regla de la mano derecha respecto
  // a n (u1 x u2 = n). El ángulo positivo va de u1 hacia u2.
  static void basis(int axis, double n[3], double u1[3], double u2[3]) {
    if (axis == axis_x) {
      n[0] = 1; n[1] = 0; n[2] = 0;
      u1[0] = 0; u1[1] = 1; u1[2] = 0;
      u2[0] = 0; u2[1] = 0; u2[2] = 1;
    } else if (axis == axis_y) {
      n[0] = 0; n[1] = 1; n[2] = 0;
      u1[0] = 0; u1[1] = 0; u1[2] = 1;
      u2[0] = 1; u2[1] = 0; u2[2] = 0;
    } else {
      n[0] = 0; n[1] = 0; n[2] = 1;
      u1[0] = 1; u1[1] = 0; u1[2] = 0;
      u2[0] = 0; u2[1] = 1; u2[2] = 0;
    }
  }

  // gluCylinder dibuja a lo largo de +Z; se rota el sistema para que apunte a
  // +X (90° en Y) o a +Y (-90° en X). El eje Z no necesita rotación.
  static void arrow_axis(int axis, double radius, double tip_radius, double length) {
    glPushMatrix();

    if (axis == axis_x)
      glRotatef(90.f, 0.f, 1.f, 0.f);
    else if (axis == axis_y)
      glRotatef(-90.f, 1.f, 0.f, 0.f);

    const double shaft = length * 0.8;
    const double tip = length * 0.2;

    gluCylinder(quadric(), radius, radius, shaft, 12, 1);
    glTranslatef(0.f, 0.f, static_cast<float>(shaft));
    gluCylinder(quadric(), tip_radius, 0.0, tip, 12, 1);

    glPopMatrix();
  }

  // Sector de anillo (triangle strip) en el plano perpendicular al eje.
  // Se deja un hueco de 90° (sweep=270°) para apreciar la orientación.
  static void arc(int axis, double radius, double width, double sweep) {
    double n[3], u1[3], u2[3];
    basis(axis, n, u1, u2);

    glNormal3f(static_cast<float>(n[0]), static_cast<float>(n[1]), static_cast<float>(n[2]));

    const double inner = radius - width / 2;
    const double outer = radius + width / 2;
    constexpr int segments = 48;

    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= segments; ++i) {
      const double a = sweep * i / segments;
      const double c = std::cos(a);
      const double s = std::sin(a);

      glVertex3d(u1[0] * outer * c + u2[0] * outer * s,
                 u1[1] * outer * c + u2[1] * outer * s,
                 u1[2] * outer * c + u2[2] * outer * s);
      glVertex3d(u1[0] * inner * c + u2[0] * inner * s,
                 u1[1] * inner * c + u2[1] * inner * s,
                 u1[2] * inner * c + u2[2] * inner * s);
    }
    glEnd();
  }

  inline void draw(const Matrix4& matrix, float size) {
    if (size < 1e-3f)
      size = 1.0f;

    MatrixGuard _guard;
    translate_to(matrix);

    const double radius = size * 1.6;
    const double width = size * 0.10;
    constexpr double sweep = 1.5 * pi;

    glColor3ub(255, 0, 0);
    arrow_axis(axis_x, size * 0.02, size * 0.05, size * 1.6);
    arc(axis_x, radius, width, sweep);

    glColor3ub(0, 255, 0);
    arrow_axis(axis_y, size * 0.02, size * 0.05, size * 1.6);
    arc(axis_y, radius, width, sweep);

    glColor3ub(0, 0, 255);
    arrow_axis(axis_z, size * 0.02, size * 0.05, size * 1.6);
    arc(axis_z, radius, width, sweep);
  }

  // Colores de picking: R=1..3 flechas (traslación), R=4..6 arcos (rotación),
  // y G=0xFF marca cualquier parte del gizmo (los objetos usan G=0). Así un
  // solo glReadPixels distingue gizmo de objeto y qué eje se pulsó.
  inline void draw_pick(const Matrix4& matrix, float size) {
    if (size < 1e-3f)
      size = 1.0f;

    MatrixGuard _guard;
    translate_to(matrix);

    const double radius = size * 1.6;
    const double width = size * 0.16;
    constexpr double sweep = 1.5 * pi;

    glColor3ub(axis_x, 0xFF, 0);
    arrow_axis(axis_x, size * 0.05, size * 0.09, size * 1.6);
    glColor3ub(rotation_x, 0xFF, 0);
    arc(axis_x, radius, width, sweep);

    glColor3ub(axis_y, 0xFF, 0);
    arrow_axis(axis_y, size * 0.05, size * 0.09, size * 1.6);
    glColor3ub(rotation_y, 0xFF, 0);
    arc(axis_y, radius, width, sweep);

    glColor3ub(axis_z, 0xFF, 0);
    arrow_axis(axis_z, size * 0.05, size * 0.09, size * 1.6);
    glColor3ub(rotation_z, 0xFF, 0);
    arc(axis_z, radius, width, sweep);
  }
}

#endif
