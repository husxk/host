#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>

#include "client.h"
#include "socket_io.h"

class LocalClient : public Client
{
public:
    using Path = std::filesystem::path;

    static std::unique_ptr<LocalClient> connect(const Path &socket_path);

    IoResult read(char *buf, std::size_t max) override;
    IoResult write(const char *data, std::size_t n) override;

private:
    explicit LocalClient(int fd);
};
