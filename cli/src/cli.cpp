#include "cli.h"

#include <chrono>
#include <cstdarg>
#include <format>
#include <optional>
#include <sstream>
#include <utility>
#include <variant>
#include <vector>

#include "command.h"

namespace
{

using Args = std::vector<std::string>;

template <typename T>
std::optional<Command> make_no_args(const Args &args)
{
    if (!args.empty())
    {
        return std::nullopt;
    }

    return T {};
}

template <typename T>
std::optional<Command> make_one_arg(const Args &args)
{
    if (args.size() != 1)
    {
        return std::nullopt;
    }

    return T {args[0]};
}

template <typename T>
std::optional<Command> make_optional_arg(const Args &args)
{
    if (args.size() > 1)
    {
        return std::nullopt;
    }

    return T {args.empty() ? "" : args[0]};
}

std::optional<Command> make_write(const Args &args)
{
    if (args.size() != 2)
    {
        return std::nullopt;
    }

    std::vector<char> data(args[1].begin(), args[1].end());

    if (!data.empty())
    {
        data.push_back('\n');
    }

    return WriteCommand {args[0], std::move(data)};
}

std::optional<Command> make_mv(const Args &args)
{
    if (args.size() != 2)
    {
        return std::nullopt;
    }

    return MvCommand {args[0], args[1]};
}

bool handle_none(Cli &, Command &, const Response &)
{
    return true;
}

bool handle_ls(Cli &cli, Command &, const Response &response)
{
    if (const auto *ls = std::get_if<LsReply>(&response.body))
    {
        for (const std::string &entry : ls->entries)
        {
            cli.print("%s", entry.c_str());
        }
    }

    return true;
}

bool handle_show(Cli &cli, Command &command, const Response &response)
{
    const std::vector<char> &payload = response.payload;

    cli.print_raw(payload.data(), payload.size());

    if (response.status == Response::Status::MoreData && !payload.empty())
    {
        std::get<ShowCommand>(command).offset += payload.size();
        return false;
    }

    cli.print_raw("\n", 1);
    return true;
}

bool handle_stat(Cli &cli, Command &, const Response &response)
{
    const auto *info = std::get_if<StatReply>(&response.body);

    if (info == nullptr)
    {
        return true;
    }

    const std::chrono::sys_seconds mtime_point {std::chrono::seconds {info->mtime}};
    const std::string              mtime = std::format("{:%Y-%m-%d %H:%M:%S}", mtime_point);

    cli.print("type:  %s", info->file_type == EntryType::File ? "file" : "dir");
    cli.print("size:  %llu", static_cast<unsigned long long>(info->size));
    cli.print("mtime: %s UTC", mtime.c_str());

    return true;
}

bool handle_df(Cli &cli, Command &, const Response &response)
{
    const auto *info = std::get_if<DfReply>(&response.body);

    if (info == nullptr)
    {
        return true;
    }

    cli.print("size:  %llu", static_cast<unsigned long long>(info->capacity));
    cli.print("used:  %llu", static_cast<unsigned long long>(info->capacity - info->free));
    cli.print("avail: %llu", static_cast<unsigned long long>(info->available));

    return true;
}

bool handle_du(Cli &cli, Command &, const Response &response)
{
    const auto *usage = std::get_if<DuReply>(&response.body);

    if (usage == nullptr)
    {
        return true;
    }

    cli.print("size: %llu", static_cast<unsigned long long>(usage->size));

    return true;
}

struct Entry
{
    const char *name;
    const char *usage;
    const char *description;
    std::optional<Command> (*make)(const Args &args);
    bool (*handle_result)(Cli &cli, Command &command, const Response &response);
    bool raw_rest;
};

constexpr Entry entries[] = {
    {"ls", "ls [dir]", "list directory contents", make_optional_arg<LsCommand>, handle_ls, false},
    {"show", "show <file>", "print file contents", make_one_arg<ShowCommand>, handle_show, false},
    {"write", "write <file> [text]", "append text to file", make_write, handle_none, true},
    {"stat", "stat <path>", "show file info", make_one_arg<StatCommand>, handle_stat, false},
    {"mkdir", "mkdir <dir>", "create directory", make_one_arg<MkdirCommand>, handle_none, false},
    {"mv", "mv <src> <dst>", "move or rename", make_mv, handle_none, false},
    {"rm", "rm <path>", "remove file or empty directory", make_one_arg<RmCommand>, handle_none, false},
    {"df", "df", "show disk space", make_no_args<DfCommand>, handle_df, false},
    {"du", "du [path]", "show disk usage", make_optional_arg<DuCommand>, handle_du, false},
};

const Entry *find_entry(const std::string &name)
{
    for (const Entry &entry : entries)
    {
        if (name == entry.name)
        {
            return &entry;
        }
    }

    return nullptr;
}

} // namespace

Cli::Cli(RemoteDispatcher &dispatcher, FILE *in, FILE *out)
    : dispatcher(dispatcher)
    , in(in)
    , out(out)
{
}

void Cli::run()
{
    std::string line;
    line.reserve(Cli::line_reserve);

    do
    {
        std::fputs(Cli::prompt, this->out);
        std::fflush(this->out);

        if (!this->read_line(line))
        {
            std::fputc('\n', this->out);
            return;
        }
    } while (this->execute(line));
}

void Cli::print(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);

    std::vfprintf(this->out, fmt, args);

    va_end(args);

    std::fputc('\n', this->out);
    std::fflush(this->out);
}

void Cli::print_raw(const char *data, std::size_t n)
{
    std::fwrite(data, 1, n, this->out);
    std::fflush(this->out);
}

bool Cli::read_line(std::string &line)
{
    line.clear();

    int c;

    while ((c = std::fgetc(this->in)) != EOF)
    {
        if (c == '\n')
        {
            return true;
        }

        line.push_back(static_cast<char>(c));
    }

    return !line.empty();
}

bool Cli::execute(const std::string &line)
{
    std::istringstream stream(line);
    std::string        name;
    std::string        arg;
    Args               args;

    if (!(stream >> name))
    {
        return true;
    }

    const Entry *entry = find_entry(name);

    if (entry != nullptr && entry->raw_rest)
    {
        if (stream >> arg)
        {
            std::string rest;

            // Skip the single separator after the path; the rest is raw data.
            stream.get();
            std::getline(stream, rest);

            args.push_back(arg);
            args.push_back(rest);
        }
    }
    else
    {
        while (stream >> arg)
        {
            args.push_back(arg);
        }
    }

    if (name == Cli::help_name)
    {
        if (!args.empty())
        {
            this->print("usage: %s", Cli::help_name);
            return true;
        }

        this->print_help();
        return true;
    }

    if (name == Cli::exit_name)
    {
        if (!args.empty())
        {
            this->print("usage: %s", Cli::exit_name);
            return true;
        }

        return false;
    }

    if (entry == nullptr)
    {
        this->print("unknown command: %s", name.c_str());
        return true;
    }

    std::optional<Command> command = entry->make(args);

    if (!command)
    {
        this->print("usage: %s", entry->usage);
        return true;
    }

    std::optional<Response> response;

    do
    {
        response = this->dispatcher.dispatch(*command);

        if (!response)
        {
            this->print("connection lost");
            return false;
        }
    } while (!entry->handle_result(*this, *command, *response));

    std::fputc('\n', this->out);

    switch (response->status)
    {
    case Response::Status::Ok:
        return true;

    case Response::Status::Failed:
        this->print("%s failed\n", name.c_str());
        return true;

    case Response::Status::Invalid:
        this->print("%s: invalid request\n", name.c_str());
        return true;

    default:
        this->print("%s: unexpected state\n", name.c_str());
        return true;
    }
}

void Cli::print_help()
{
    this->print("commands:");

    for (const Entry &entry : entries)
    {
        this->print("  %-20s %s", entry.usage, entry.description);
    }

    this->print("  %-20s %s", Cli::help_name, "show this help");
    this->print("  %-20s %s", Cli::exit_name, "quit");

    std::fputc('\n', this->out);
}
