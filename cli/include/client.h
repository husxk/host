#pragma once

#include <cstddef>

#include "socket_io.h"

class Client
{
public:
    Client(const Client &)            = delete;
    Client &operator=(const Client &) = delete;
    virtual ~Client();

    int fd() const;

    virtual IoResult read(char *buf, std::size_t max)       = 0;
    virtual IoResult write(const char *data, std::size_t n) = 0;

protected:
    explicit Client(int client_fd);

private:
    int client_fd = -1;
};
