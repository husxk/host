#pragma once

#include <filesystem>
#include <optional>

#include "socket_io.h"

class LocalSession
{
public:
    using Path = std::filesystem::path;

    static std::optional<LocalSession> open(const Path &socket_path);

    LocalSession(const LocalSession &)            = delete;
    LocalSession &operator=(const LocalSession &) = delete;
    LocalSession(LocalSession &&other) noexcept;
    LocalSession &operator=(LocalSession &&)      = delete;
    ~LocalSession();

    bool wait(int timeout_ms);
    bool accept();
    bool wait_and_accept();
    void disconnect();
    bool connected() const;

    IoResult read(char *buf, std::size_t max);
    IoResult write(const char *data, std::size_t n);

private:
    LocalSession(int listen_fd, Path socket_path);

    int  listen_fd = -1;
    int  client_fd = -1;
    Path socket_path;
};
