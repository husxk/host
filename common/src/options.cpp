#include "options.h"

#include <utility>

#include <getopt.h>

namespace
{

enum OptionId
{
    ConfigId = 'c',
};

constexpr option long_options[] = {
    {"config", required_argument, nullptr, ConfigId},
    {nullptr, 0, nullptr, 0},
};

} // namespace

Options::Options(std::string default_config_path)
    : config_path(std::move(default_config_path))
{
}

bool Options::parse(int argc, char *argv[])
{
    // 0 instead of 1 makes glibc fully reinitialize getopt, so parse can be called more than once.
    optind = 0;

    int id;

    while ((id = ::getopt_long(argc, argv, "", long_options, nullptr)) != -1)
    {
        switch (id)
        {
        case ConfigId:
            this->config_path = optarg;
            break;

        default:
            return false;
        }
    }

    return optind == argc;
}

const std::string &Options::get_config_path() const
{
    return this->config_path;
}
