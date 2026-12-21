#pragma once

#include <memory>

#include "command/command_dispatcher.h"
#include "session/session.h"
#include "socket_io.h"

class RemoteSession : public Session
{
public:
    RemoteSession(int client_fd, std::shared_ptr<CommandDispatcher> dispatcher);

protected:
    IoResult read(char *buf, std::size_t max) override;
    IoResult write(const char *data, std::size_t n) override;
};
