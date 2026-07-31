#ifndef COMMAND_CREATE_HPP
#define COMMAND_CREATE_HPP

#include "Command.hpp"

struct ShapeCommand {
  static constexpr std::string_view name = "shape";

  static void execute(std::stringstream& args, CommandContext& ctx) {
    if (auto shape = Shape::deserialize_from_drawable(args)) {
      ctx.shapes.push_back(*shape);
      ctx.set_msg("shape created");
    } else {
      ctx.set_msg("failed to create shape");
    }
  }
};

#endif
