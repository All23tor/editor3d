#ifndef COMMAND_FILEIO_HPP
#define COMMAND_FILEIO_HPP

#include "Command.hpp"

#include <fstream>

struct SaveCommand {
  static constexpr std::string_view name = "save";

  static void execute(std::stringstream& args, CommandContext& ctx) {
    std::string file_name;
    if (!(args >> file_name)) {
      ctx.set_msg("usage: save <filename>");
      return;
    }

    std::ofstream ofs(file_name);
    for (auto&& shape : ctx.shapes)
      shape.serialize(ofs), ofs << '\n';
    ctx.set_msg("saved to " + file_name);
  }
};

struct LoadCommand {
  static constexpr std::string_view name = "load";

  static void execute(std::stringstream& args, CommandContext& ctx) {
    std::string file_name;
    if (!(args >> file_name)) {
      ctx.set_msg("usage: load <filename>");
      return;
    }

    ctx.shapes.clear();
    std::ifstream ifs(file_name);
    while (auto shape = Shape::deserialize(ifs))
      ctx.shapes.push_back(std::move(*shape));
    ctx.set_msg("loaded " + file_name);
  }
};

#endif
