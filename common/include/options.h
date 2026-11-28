#pragma once

#include <string>

class Options
{
public:
    explicit Options(std::string default_config_path);

    bool parse(int argc, char *argv[]);

    const std::string &get_config_path() const;

private:
    std::string config_path;
};
