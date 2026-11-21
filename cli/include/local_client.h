#pragma once

#include <filesystem>
#include <optional>

#include "socket_io.h"

class LocalClient
{
public:
    using Path = std::filesystem::path;

    static std::optional<LocalClient> connect(const Path &socket_path);

    LocalClient(const LocalClient &)            = delete;
    LocalClient &operator=(const LocalClient &) = delete;
    LocalClient(LocalClient &&other) noexcept;
    LocalClient &operator=(LocalClient &&)      = delete;
    ~LocalClient();

    IoResult read(char *buf, std::size_t max);
    IoResult write(const char *data, std::size_t n);

private:
    explicit LocalClient(int fd);

    int fd = -1;
};
