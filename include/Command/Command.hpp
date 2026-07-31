#ifndef COMMAND_CORE_HPP
#define COMMAND_CORE_HPP

#include "../Shape.hpp"

#include <concepts>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

template <class T>
concept Command = requires(std::stringstream& ss, struct CommandContext& ctx) {
  { T::name } -> std::convertible_to<std::string_view>;
  { T::execute(ss, ctx) } -> std::same_as<void>;
};

struct CommandContext {
  std::vector<Shape> shapes;
  std::size_t selected_idx = -1;

  void set_msg(std::string msg) {
    message = std::move(msg);
    message_ticks = 300;
  }

  void draw_message(int x, int y) const {
    if (message_ticks > 0) {
      glRasterPos2i(x, y);
      glutBitmapString(
        GLUT_BITMAP_HELVETICA_12,
        reinterpret_cast<const unsigned char*>(message.c_str())
      );
      --message_ticks;
    }
  }

private:
  mutable std::string message;
  mutable int message_ticks = 0;
};

#endif
