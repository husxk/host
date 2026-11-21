#pragma once

#include <cstddef>

enum class IoStatus
{
    Ok,
    WouldBlock,
    Closed,
    Error,
};

struct IoResult
{
    IoStatus    status;
    std::size_t n;
};

IoResult socket_read(int fd, char *buf, std::size_t max);
IoResult socket_write(int fd, const char *data, std::size_t n);
