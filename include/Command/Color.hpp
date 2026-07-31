#ifndef COMMAND_COLOR_HPP
#define COMMAND_COLOR_HPP

#include "Command.hpp"

struct ColorCommand {
  static constexpr std::string_view name = "color";

  static void execute(std::stringstream& args, CommandContext& ctx) {
    if (ctx.selected_idx == -1) {
      ctx.set_msg("no shape selected");
      return;
    }

    auto&& shape = ctx.shapes[ctx.selected_idx];
    if (unsigned r, g, b; args >> r >> g >> b) {
      shape.color.r = r, shape.color.g = g, shape.color.b = b;
      ctx.set_msg("color set");
    } else {
      ctx.set_msg("usage: color <r> <g> <b>");
    }
  }
};

#endif
