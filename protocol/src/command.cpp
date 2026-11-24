#include "command.h"

#include <utility>

namespace
{

template <std::size_t... I>
std::optional<Command> make(std::string_view name, std::index_sequence<I...>)
{
    std::optional<Command> command;

    ((name == std::variant_alternative_t<I, Command>::name
          ? (command = std::variant_alternative_t<I, Command> {}, true)
          : false) ||
     ...);

    return command;
}

} // namespace

std::optional<Command> make_command(std::string_view name)
{
    return make(name, std::make_index_sequence<std::variant_size_v<Command>> {});
}
