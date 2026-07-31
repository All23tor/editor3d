#include "Camera.hpp"
#include "Scene.hpp"
#include "InputBuffer.hpp"
#include "CommandHandler.hpp"
#include "Gizmo.hpp"

#include <cmath>
#include <ranges>

struct Editor3D {
  Camera camera;
  InputBuffer input;
  CommandHandler command_handler;

  void draw_gizmo() const {
    if (command_handler.ctx.selected_idx >= command_handler.ctx.shapes.size())
      return;

    Gizmo::draw(
      command_handler.ctx.shapes[command_handler.ctx.selected_idx].matrix,
      command_handler.ctx.shapes[command_handler.ctx.selected_idx]
        .world_radius()
    );
  }

  void display() const {
    camera.apply();

    command_handler.draw_shapes();
    draw_gizmo();

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, WIDTH, 0, HEIGHT);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glColor3ub(255, 255, 255);
    input.draw(10, HEIGHT - 20);

    glColor3ub(200, 200, 200);
    command_handler.ctx.draw_message(10, HEIGHT - 36);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
  }

  void idle() {
    input.idle([this](std::string command) {
      std::stringstream ss(command);
      command_handler.execute(ss);
    });
  }

  void keyboard(unsigned char key, int, int) {
    input.keyboard(key);
  }

  void special(int key, int, int) {
    input.special(key);
  }

  mutable bool mouse_moved = false;
  int drag_axis = Gizmo::axis_none;
  bool drag_rotates = false;
  double drag_origin[3] = {};
  double drag_last_s = 0.0;
  double drag_last_angle = 0.0;

  static bool
  unproject(int x, int y, double win_z, double& wx, double& wy, double& wz) {
    GLint viewport[4];
    GLdouble modelview[16];
    GLdouble projection[16];
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetDoublev(GL_MODELVIEW_MATRIX, modelview);
    glGetDoublev(GL_PROJECTION_MATRIX, projection);

    // GLUT entrega y con origen arriba; glReadPixels/gluUnProject lo quieren abajo.
    return gluUnProject(
             x,
             viewport[3] - y,
             win_z,
             modelview,
             projection,
             viewport,
             &wx,
             &wy,
             &wz
           ) == GL_TRUE;
  }

  // Coordenada del cursor sobre el eje de traslación. Se dispara un rayo desde
  // el píxel y se interseca con el plano que pasa por el centro del objeto y es
  // perpendicular a la cámara; la proyección del punto sobre el eje da s.
  double axis_coordinate(int x, int y) {
    double ox, oy, oz, fx, fy, fz;
    if (!unproject(x, y, 0.0, ox, oy, oz) || !unproject(x, y, 1.0, fx, fy, fz))
      return drag_last_s;

    double dx = fx - ox, dy = fy - oy, dz = fz - oz;
    double len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 1e-9)
      return drag_last_s;
    dx /= len;
    dy /= len;
    dz /= len;

    // La normal del plano es la dirección de la vista, extraída de la tercera
    // fila de la matriz de vista (el -Z de la cámara).
    GLdouble mv[16];
    glGetDoublev(GL_MODELVIEW_MATRIX, mv);
    double nx = -mv[2], ny = -mv[6], nz = -mv[10];
    double nlen = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (nlen < 1e-9)
      return drag_last_s;
    nx /= nlen;
    ny /= nlen;
    nz /= nlen;

    double denom = nx * dx + ny * dy + nz * dz;
    if (std::fabs(denom) < 1e-6)
      return drag_last_s;

    double t = ((drag_origin[0] - ox) * nx + (drag_origin[1] - oy) * ny +
                (drag_origin[2] - oz) * nz) /
      denom;
    double qx = ox + t * dx, qy = oy + t * dy, qz = oz + t * dz;

    double ax = 0.0, ay = 0.0, az = 0.0;
    if (drag_axis == Gizmo::axis_x)
      ax = 1.0;
    else if (drag_axis == Gizmo::axis_y)
      ay = 1.0;
    else if (drag_axis == Gizmo::axis_z)
      az = 1.0;

    return (qx - drag_origin[0]) * ax + (qy - drag_origin[1]) * ay +
      (qz - drag_origin[2]) * az;
  }

  // Ángulo de rotación: se interseca el rayo con el plano de rotación (normal
  // = eje) y se mide atan2(proyección sobre u2, proyección sobre u1); el signo
  // sigue la regla de la mano derecha alrededor del eje (u1 x u2 = eje).
  double rotation_angle(int x, int y) {
    double ox, oy, oz, fx, fy, fz;
    if (!unproject(x, y, 0.0, ox, oy, oz) || !unproject(x, y, 1.0, fx, fy, fz))
      return drag_last_angle;

    double dx = fx - ox, dy = fy - oy, dz = fz - oz;
    double len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 1e-9)
      return drag_last_angle;
    dx /= len;
    dy /= len;
    dz /= len;

    double n[3], u1[3], u2[3];
    Gizmo::basis(drag_axis, n, u1, u2);

    double denom = n[0] * dx + n[1] * dy + n[2] * dz;
    if (std::fabs(denom) < 1e-6)
      return drag_last_angle;

    double t = ((drag_origin[0] - ox) * n[0] + (drag_origin[1] - oy) * n[1] +
                (drag_origin[2] - oz) * n[2]) /
      denom;
    double qx = ox + t * dx, qy = oy + t * dy, qz = oz + t * dz;

    double vx = qx - drag_origin[0], vy = qy - drag_origin[1],
           vz = qz - drag_origin[2];
    return std::atan2(
      vx * u2[0] + vy * u2[1] + vz * u2[2],
      vx * u1[0] + vy * u1[1] + vz * u1[2]
    );
  }

  void drag(int x, int y) {
    if (command_handler.ctx.selected_idx >= command_handler.ctx.shapes.size())
      return;

    if (drag_rotates) {
      double angle = rotation_angle(x, y);
      double delta = angle - drag_last_angle;
      drag_last_angle = angle;

      if (delta != 0.0) {
        auto& shape =
          command_handler.ctx.shapes[command_handler.ctx.selected_idx];
        if (drag_axis == Gizmo::axis_x)
          shape.rotate_world_x(delta);
        else if (drag_axis == Gizmo::axis_y)
          shape.rotate_world_y(delta);
        else
          shape.rotate_world_z(delta);
      }
      return;
    }

    double s = axis_coordinate(x, y);
    double delta = s - drag_last_s;
    drag_last_s = s;

    double ax = 0.0, ay = 0.0, az = 0.0;
    if (drag_axis == Gizmo::axis_x)
      ax = 1.0;
    else if (drag_axis == Gizmo::axis_y)
      ay = 1.0;
    else if (drag_axis == Gizmo::axis_z)
      az = 1.0;

    if (delta != 0.0)
      command_handler.ctx.shapes[command_handler.ctx.selected_idx]
        .translate_world(ax * delta, ay * delta, az * delta);
  }

  int pick(int x, int y, bool change_selection) {
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);

    if (viewport[3] == 0)
      return Gizmo::axis_none;

    glDisable(GL_LIGHTING);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluPerspective(
      45.0,
      static_cast<double>(viewport[2]) / viewport[3],
      0.1,
      1000.0
    );

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    camera.apply();

    if (command_handler.ctx.selected_idx < command_handler.ctx.shapes.size())
      Gizmo::draw_pick(
        command_handler.ctx.shapes[command_handler.ctx.selected_idx].matrix,
        command_handler.ctx.shapes[command_handler.ctx.selected_idx]
          .world_radius()
      );

    for (auto&& [idx, shape] :
         std::views::enumerate(command_handler.ctx.shapes))
      shape.draw_pick((idx + 1) & 0xFF, ((idx + 1) >> 8) & 0xFF, 0);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    unsigned char pixel[3] = {};
    glReadPixels(x, viewport[3] - y, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, pixel);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);

    // G=0xFF distingue el gizmo de los objetos (los objetos usan G=0).
    if (pixel[1] == 0xFF)
      return pixel[0];

    int picked = pixel[0] | (pixel[1] << 8);

    if (change_selection) {
      if (picked > 0)
        command_handler.ctx.selected_idx = static_cast<std::size_t>(picked) - 1;
      else
        command_handler.ctx.selected_idx = -1;
    }

    return Gizmo::axis_none;
  }

  void mouse(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
      mouse_moved = false;
      camera.mouse_button(button, state, x, y);

      // En el botón presionado se detecta si el clic cae sobre el gizmo.
      // 1..3 = flechas (traslación), 4..6 = arcos (rotación). El centro del
      // objeto se congela en drag_origin para que los deltas sean relativos.
      drag_axis = Gizmo::axis_none;
      drag_rotates = false;
      if (
        command_handler.ctx.selected_idx < command_handler.ctx.shapes.size()
      ) {
        int hit = pick(x, y, false);

        if (hit >= Gizmo::axis_x && hit <= Gizmo::rotation_z) {
          drag_axis = hit <= Gizmo::axis_z ? hit : hit - 3;
          drag_rotates = hit > Gizmo::axis_z;

          auto& matrix =
            command_handler.ctx.shapes[command_handler.ctx.selected_idx].matrix;
          drag_origin[0] = matrix(3, 0);
          drag_origin[1] = matrix(3, 1);
          drag_origin[2] = matrix(3, 2);

          if (drag_rotates)
            drag_last_angle = rotation_angle(x, y);
          else
            drag_last_s = axis_coordinate(x, y);
        }
      }
    } else if (button == GLUT_LEFT_BUTTON && state == GLUT_UP) {
      camera.mouse_button(button, state, x, y);

      if (drag_axis == Gizmo::axis_none && !mouse_moved)
        pick(x, y, true);

      drag_axis = Gizmo::axis_none;
    } else {
      camera.mouse_button(button, state, x, y);
    }
  }

  void motion(int x, int y) {
    mouse_moved = true;

    if (drag_axis != Gizmo::axis_none)
      drag(x, y);
    else
      camera.mouse_motion(x, y);
  }
};

int main() {
  play_scene<Editor3D>("Editor3D");
}
