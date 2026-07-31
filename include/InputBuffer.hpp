#ifndef INPUT_BUFFER_HPP
#define INPUT_BUFFER_HPP

#include <GL/freeglut.h>
#include <queue>
#include <string>

class InputBuffer {
  static constexpr unsigned char enter_1 = '\r';
  static constexpr unsigned char enter_2 = '\n';
  static constexpr unsigned char backspace_1 = '\b';
  static constexpr unsigned char backspace_2 = 127;
  static constexpr unsigned char escape = 27;
  static constexpr unsigned char printable_min = 32;
  static constexpr unsigned char printable_max = 126;

  std::queue<std::string> commands;
  std::string current_command;

public:
  void draw(int x, int y) const {
    glRasterPos2i(x, y);
    std::string prompt = "> " + current_command;
    glutBitmapString(
      GLUT_BITMAP_HELVETICA_12,
      reinterpret_cast<const unsigned char*>(prompt.c_str())
    );
  }

  void keyboard(unsigned char key) {
    if (key == enter_1 || key == enter_2) {
      commands.push(current_command);
      current_command.clear();
    } else if (key == backspace_1 || key == backspace_2) {
      if (!current_command.empty())
        current_command.pop_back();
    } else if (key == escape) {
      current_command.clear();
    } else if (key >= printable_min && key <= printable_max) {
      current_command += key;
    }
  }

  void special(int) {}

  template <class F>
  void idle(F&& process) {
    if (commands.empty())
      return;

    std::string command = std::move(commands.front());
    commands.pop();
    process(std::move(command));
  }
};

#endif
