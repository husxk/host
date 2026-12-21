#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "command/command_dispatcher.h"
#include "session/session.h"

class TcpListener
{
public:
    static std::optional<TcpListener> open(const std::string &address, std::uint16_t port);

    TcpListener(const TcpListener &)            = delete;
    TcpListener &operator=(const TcpListener &) = delete;
    TcpListener(TcpListener &&other) noexcept;
    TcpListener &operator=(TcpListener &&)      = delete;
    ~TcpListener();

    int           fd() const;
    std::uint16_t port() const;

    std::unique_ptr<Session> accept(std::shared_ptr<CommandDispatcher> dispatcher);

private:
    explicit TcpListener(int listen_fd);

    int listen_fd = -1;
};
