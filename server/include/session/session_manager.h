#pragma once

#include <memory>
#include <vector>

#include "command/command_dispatcher.h"
#include "session/local_session.h"

class SessionManager
{
public:
    SessionManager(LocalSession session, std::shared_ptr<CommandDispatcher> dispatcher);

    void run();

private:
    void process(LocalSession &session, short revents);

    std::vector<LocalSession>          sessions;
    std::shared_ptr<CommandDispatcher> dispatcher;
};
