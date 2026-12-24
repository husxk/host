#pragma once

#include <string>

class ClientOptions
{
public:
    enum class Mode
    {
        Local,
        Remote,
    };

    explicit ClientOptions(std::string default_config_path);

    bool parse(int argc, char *argv[]);

    const std::string &get_config_path() const;
    Mode               get_mode() const;

private:
    std::string config_path;
    Mode        mode = Mode::Remote;
};
