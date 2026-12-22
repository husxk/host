#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "command/command_dispatcher.h"
#include "session/listener.h"
#include "session/session.h"

class TcpListener : public Listener
{
public:
    static std::unique_ptr<TcpListener> open(const std::string &address, std::uint16_t port);

    std::uint16_t port() const;

    std::unique_ptr<Session> accept(std::shared_ptr<CommandDispatcher> dispatcher) override;

private:
    explicit TcpListener(int listen_fd);
};
