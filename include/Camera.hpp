#ifndef CAMERA_HPP
#define CAMERA_HPP

#include <GL/freeglut_std.h>
#include <cmath>

class Camera {
  double cam_x = 5.0;
  double cam_y = 5.0;
  double cam_z = 5.0;

  double yaw = std::atan2(-cam_x, cam_z);
  double pitch = std::asin(-cam_y / std::hypot(cam_x, cam_y, cam_z));

  bool rotating = false;
  int last_mouse_x = 0;
  int last_mouse_y = 0;

public:
  void apply() const {
    const double dx = std::cos(pitch) * std::sin(yaw);
    const double dy = std::sin(pitch);
    const double dz = -std::cos(pitch) * std::cos(yaw);

    const double cx = cam_x + dx;
    const double cy = cam_y + dy;
    const double cz = cam_z + dz;

    gluLookAt(cam_x, cam_y, cam_z, cx, cy, cz, 0.0, 1.0, 0.0);
  }

  void mouse_button(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
      rotating = (state == GLUT_DOWN);

      last_mouse_x = x;
      last_mouse_y = y;
    }

    if (button == 3) {
      const double speed = 0.5;

      cam_x += speed * std::cos(pitch) * std::sin(yaw);
      cam_y += speed * std::sin(pitch);
      cam_z += speed * -std::cos(pitch) * std::cos(yaw);
    }

    if (button == 4) {
      const double speed = 0.5;

      cam_x -= speed * std::cos(pitch) * std::sin(yaw);
      cam_y -= speed * std::sin(pitch);
      cam_z -= speed * -std::cos(pitch) * std::cos(yaw);
    }
  }

  void mouse_motion(int x, int y) {
    if (!rotating)
      return;

    const int dx = x - last_mouse_x;
    const int dy = y - last_mouse_y;

    constexpr double sensitivity = 0.005;

    yaw += dx * sensitivity;
    pitch -= dy * sensitivity;

    constexpr double limit = 1.55;

    if (pitch > limit)
      pitch = limit;

    if (pitch < -limit)
      pitch = -limit;

    last_mouse_x = x;
    last_mouse_y = y;
  }
};

#endif
