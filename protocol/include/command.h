#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

struct LsCommand
{
    static constexpr const char *name = "ls";

    std::string path;
};

struct ShowCommand
{
    static constexpr const char *name = "show";

    std::string   path;
    std::uint64_t offset = 0;
};

struct WriteCommand
{
    static constexpr const char *name = "write";

    std::string       path;
    std::vector<char> data;
};

struct StatCommand
{
    static constexpr const char *name = "stat";

    std::string path;
};

struct MkdirCommand
{
    static constexpr const char *name = "mkdir";

    std::string path;
};

struct MvCommand
{
    static constexpr const char *name = "mv";

    std::string src;
    std::string dst;
};

struct RmCommand
{
    static constexpr const char *name = "rm";

    std::string path;
};

struct DfCommand
{
    static constexpr const char *name = "df";
};

struct DuCommand
{
    static constexpr const char *name = "du";

    std::string path;
};

using Command = std::variant<LsCommand,
                             ShowCommand,
                             WriteCommand,
                             StatCommand,
                             MkdirCommand,
                             MvCommand,
                             RmCommand,
                             DfCommand,
                             DuCommand>;

std::optional<Command> make_command(std::string_view name);
