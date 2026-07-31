#ifndef COMMAND_HANDLER_HPP
#define COMMAND_HANDLER_HPP

#include "Command/Command.hpp"
#include "Command/FileIO.hpp"
#include "Command/View.hpp"
#include "Command/Color.hpp"
#include "Command/Transform.hpp"
#include "Command/Create.hpp"

class CommandHandler {
  using Variant = std::variant<
    SaveCommand,
    LoadCommand,
    ListCommand,
    SelectCommand,
    ColorCommand,
    ScaleCommand,
    TranslateCommand,
    RotateCommand,
    ShapeCommand>;

public:
  CommandContext ctx;

  void draw_shapes() const {
    for (auto&& shape : ctx.shapes)
      shape.draw();

    if (ctx.selected_idx < ctx.shapes.size())
      ctx.shapes[ctx.selected_idx].draw_selected();
  }

  void execute(std::stringstream& args) {
    std::string name;
    args >> name;

    [&]<std::size_t I = 0>(this auto&& rec) {
      using C = std::variant_alternative_t<I, Variant>;
      if (name == C::name)
        C::execute(args, ctx);
      else if constexpr (I + 1 < std::variant_size_v<Variant>)
        rec.template operator()<I + 1>();
      else
        ctx.set_msg(std::string("unknown command: ") + std::string(name));
    }();
  }
};

#endif
