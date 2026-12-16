#pragma once

#include <filesystem>
#include <optional>

#include "session/local_session.h"

class LocalListener
{
public:
    using Path = std::filesystem::path;

    static std::optional<LocalListener> open(const Path &socket_path);

    LocalListener(const LocalListener &)            = delete;
    LocalListener &operator=(const LocalListener &) = delete;
    LocalListener(LocalListener &&other) noexcept;
    LocalListener &operator=(LocalListener &&)      = delete;
    ~LocalListener();

    int fd() const;

    std::optional<LocalSession> accept();

private:
    LocalListener(int listen_fd, Path socket_path);

    int  listen_fd = -1;
    Path socket_path;
};
