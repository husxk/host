#include "client_options.h"

#include <utility>

#include <getopt.h>

#include "logger.h"

namespace
{

enum OptionId
{
    ConfigId = 'c',
    LocalId  = 'l',
    RemoteId = 'r',
};

constexpr option long_options[] = {
    {"config", required_argument, nullptr, ConfigId},
    {"local", no_argument, nullptr, LocalId},
    {"remote", no_argument, nullptr, RemoteId},
    {nullptr, 0, nullptr, 0},
};

} // namespace

ClientOptions::ClientOptions(std::string default_config_path)
    : config_path(std::move(default_config_path))
{
}

bool ClientOptions::parse(int argc, char *argv[])
{
    // 0 instead of 1 makes glibc fully reinitialize getopt, so parse can be called more than once.
    optind = 0;

    bool local  = false;
    bool remote = false;
    int  id;

    while ((id = ::getopt_long(argc, argv, "", long_options, nullptr)) != -1)
    {
        switch (id)
        {
        case ConfigId:
            this->config_path = optarg;
            break;

        case LocalId:
            local = true;
            break;

        case RemoteId:
            remote = true;
            break;

        default:
            return false;
        }
    }

    if (local && remote)
    {
        Logger::error("client_options: --local and --remote are mutually exclusive");
        return false;
    }

    this->mode = local ? Mode::Local : Mode::Remote;

    return optind == argc;
}

const std::string &ClientOptions::get_config_path() const
{
    return this->config_path;
}

ClientOptions::Mode ClientOptions::get_mode() const
{
    return this->mode;
}
