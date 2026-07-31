#ifndef COMMAND_TRANSFORM_HPP
#define COMMAND_TRANSFORM_HPP

#include "Command.hpp"

struct TranslateCommand {
  static constexpr std::string_view name = "translate";

  static void execute(std::stringstream& args, CommandContext& ctx) {
    if (ctx.selected_idx == -1) {
      ctx.set_msg("no shape selected");
      return;
    }

    float tx, ty, tz;
    if (args >> tx >> ty >> tz) {
      ctx.shapes[ctx.selected_idx].translate(tx, ty, tz);
      ctx.set_msg("translated");
    } else {
      ctx.set_msg("usage: translate <tx> <ty> <tz>");
    }
  }
};

struct ScaleCommand {
  static constexpr std::string_view name = "scale";

  static void execute(std::stringstream& args, CommandContext& ctx) {
    if (ctx.selected_idx == -1) {
      ctx.set_msg("no shape selected");
      return;
    }

    float sx, sy, sz;
    if (args >> sx >> sy >> sz) {
      ctx.shapes[ctx.selected_idx].scale(sx, sy, sz);
      ctx.set_msg("scaled");
    } else {
      ctx.set_msg("usage: scale <sx> <sy> <sz>");
    }
  }
};

struct RotateCommand {
  static constexpr std::string_view name = "rotate";

  static void execute(std::stringstream& args, CommandContext& ctx) {
    if (ctx.selected_idx == -1) {
      ctx.set_msg("no shape selected");
      return;
    }

    float angle;
    char axis;
    if (args >> axis >> angle) {
      switch (axis) {
        case 'x':
          ctx.shapes[ctx.selected_idx].rotate_x(angle);
          break;
        case 'y':
          ctx.shapes[ctx.selected_idx].rotate_y(angle);
          break;
        case 'z':
          ctx.shapes[ctx.selected_idx].rotate_z(angle);
          break;
        default:
          ctx.set_msg("usage: rotate <x|y|z> <angle>");
          return;
      }
      ctx.set_msg("rotated");
    } else {
      ctx.set_msg("usage: rotate <x|y|z> <angle>");
    }
  }
};

#endif
