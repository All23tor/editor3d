#ifndef SCENE_HPP
#define SCENE_HPP

#include <GL/freeglut_std.h>
#include <concepts>

template <class S>
concept Scene = std::invocable<decltype(&S::display), const S&> &&
  std::invocable<decltype(&S::idle), S&>;

template <class S>
concept KeyboardInput =
  std::invocable<decltype(&S::keyboard), S&, unsigned char, int, int> &&
  std::invocable<decltype(&S::special), S&, int, int, int>;

template <class S>
concept MouseInput =
  std::invocable<decltype(&S::mouse), S&, int, int, int, int> &&
  std::invocable<decltype(&S::motion), S&, int, int>;

static constexpr int WIDTH = 400;
static constexpr int HEIGHT = 400;

template <Scene S>
void play_scene(const char* title) {
  static S scene;

  int argc = 0;
  char* argv[] = {};

  glutInit(&argc, argv);
  glutInitDisplayMode(GLUT_RGBA | GLUT_DOUBLE | GLUT_DEPTH);
  glutInitWindowSize(WIDTH, HEIGHT);
  glutInitWindowPosition(0, 0);
  glutCreateWindow(title);

  glEnable(GL_DEPTH_TEST);
  glEnable(GL_LIGHTING);
  glEnable(GL_LIGHT0);
  glEnable(GL_NORMALIZE);
  glEnable(GL_COLOR_MATERIAL);
  glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();

  gluPerspective(45.0, static_cast<double>(WIDTH) / HEIGHT, 0.1, 1000.0);

  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  glClearColor(0.f, 0.f, 0.f, 1.f);

  glutDisplayFunc([]() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    scene.display();

    glutSwapBuffers();
  });

  if constexpr (KeyboardInput<S>) {
    glutKeyboardFunc([](unsigned char key, int x, int y) {
      scene.keyboard(key, x, y);
    });

    glutSpecialFunc([](int key, int x, int y) { scene.special(key, x, y); });
  }

  if constexpr (MouseInput<S>) {
    glutMouseFunc([](int button, int state, int x, int y) {
      scene.mouse(button, state, x, y);
    });

    glutMotionFunc([](int x, int y) { scene.motion(x, y); });
  }

  glutIdleFunc([]() {
    scene.idle();
    glutPostRedisplay();
  });

  glutReshapeFunc([](int width, int height) {
    if (height == 0)
      height = 1;

    glViewport(0, 0, width, height);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();

    gluPerspective(45.0, static_cast<double>(width) / height, 0.1, 1000.0);

    glMatrixMode(GL_MODELVIEW);
  });

  glutMainLoop();
}

#endif
