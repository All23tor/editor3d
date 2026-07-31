#ifndef MATRIX_UTILS_HPP
#define MATRIX_UTILS_HPP

#include <GL/freeglut_std.h>

#include <cmath>

struct Matrix4 {
  float data[16];

  float& operator()(int col, int row) { return data[col * 4 + row]; }
  float operator()(int col, int row) const { return data[col * 4 + row]; }

  float& operator[](int i) { return data[i]; }
  float operator[](int i) const { return data[i]; }

  const float* ptr() const { return data; }

  float* begin() { return data; }
  float* end() { return data + 16; }
  const float* begin() const { return data; }
  const float* end() const { return data + 16; }

  Matrix4 operator*(const Matrix4& r) const {
    Matrix4 m = {};
    for (int col = 0; col < 4; ++col)
      for (int row = 0; row < 4; ++row)
        for (int k = 0; k < 4; ++k)
          m(col, row) += (*this)(k, row) * r(col, k);
    return m;
  }

  Matrix4& operator*=(const Matrix4& r) {
    *this = *this * r;
    return *this;
  }

  static Matrix4 identity() {
    Matrix4 m = {};
    m(0, 0) = 1.f; m(1, 1) = 1.f; m(2, 2) = 1.f; m(3, 3) = 1.f;
    return m;
  }

  static Matrix4 translation(float tx, float ty, float tz) {
    Matrix4 m = identity();
    m(3, 0) = tx; m(3, 1) = ty; m(3, 2) = tz;
    return m;
  }

  static Matrix4 scale(float sx, float sy, float sz) {
    Matrix4 m = {};
    m(0, 0) = sx; m(1, 1) = sy; m(2, 2) = sz; m(3, 3) = 1.f;
    return m;
  }

  static Matrix4 rotation_x(float angle) {
    float c = std::cos(angle);
    float s = std::sin(angle);
    Matrix4 m = identity();
    m(1, 1) = c;  m(2, 1) = -s;
    m(1, 2) = s;  m(2, 2) = c;
    return m;
  }

  static Matrix4 rotation_y(float angle) {
    float c = std::cos(angle);
    float s = std::sin(angle);
    Matrix4 m = identity();
    m(0, 0) = c;  m(2, 0) = s;
    m(0, 2) = -s; m(2, 2) = c;
    return m;
  }

  static Matrix4 rotation_z(float angle) {
    float c = std::cos(angle);
    float s = std::sin(angle);
    Matrix4 m = identity();
    m(0, 0) = c;  m(1, 0) = -s;
    m(0, 1) = s;  m(1, 1) = c;
    return m;
  }
};

struct MatrixGuard {
  MatrixGuard() {
    glPushMatrix();
  }

  ~MatrixGuard() {
    glPopMatrix();
  }

  MatrixGuard(const MatrixGuard&) = delete;
  MatrixGuard& operator=(const MatrixGuard&) = delete;
};

static void matrix_scope(auto&& f) {
  MatrixGuard _scope;
  f();
}

#endif
