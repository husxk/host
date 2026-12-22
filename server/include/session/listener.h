#pragma once

#include <memory>

#include "command/command_dispatcher.h"
#include "session/session.h"

class Listener
{
public:
    Listener(const Listener &)            = delete;
    Listener &operator=(const Listener &) = delete;
    virtual ~Listener();

    int fd() const;

    virtual std::unique_ptr<Session> accept(std::shared_ptr<CommandDispatcher> dispatcher) = 0;

protected:
    explicit Listener(int listen_fd);

private:
    int listen_fd = -1;
};
