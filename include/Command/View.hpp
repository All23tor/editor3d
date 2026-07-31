#ifndef COMMAND_VIEW_HPP
#define COMMAND_VIEW_HPP

#include "Command.hpp"

#include <ranges>
#include <sstream>

struct ListCommand {
  static constexpr std::string_view name = "list";

  static void execute(std::stringstream&, CommandContext& ctx) {
    std::ostringstream oss;
    for (auto&& [idx, shape] : std::views::enumerate(ctx.shapes)) {
      if (idx != ctx.selected_idx)
        oss << idx << ". ";
      else
        oss << "*. ";
      shape.serialize(oss), oss << '\n';
    }
    ctx.set_msg(oss.str());
  }
};

struct SelectCommand {
  static constexpr std::string_view name = "select";

  static void execute(std::stringstream& args, CommandContext& ctx) {
    if (std::size_t idx; (args >> idx) && idx < ctx.shapes.size()) {
      ctx.selected_idx = idx;
      ctx.set_msg("selected shape " + std::to_string(idx));
    } else {
      ctx.selected_idx = -1;
      ctx.set_msg("deselected");
    }
  }
};

#endif
