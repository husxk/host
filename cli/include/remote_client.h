#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "client.h"
#include "socket_io.h"

class RemoteClient : public Client
{
public:
    static std::unique_ptr<RemoteClient> connect(const std::string &address, std::uint16_t port);

    IoResult read(char *buf, std::size_t max) override;
    IoResult write(const char *data, std::size_t n) override;

private:
    static constexpr int connect_timeout_ms = 5000;

    explicit RemoteClient(int fd);
};
