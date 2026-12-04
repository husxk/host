#pragma once

#include <memory>
#include <vector>

#include "application_events.h"
#include "command/command_dispatcher.h"
#include "session/local_session.h"

class SessionManager
{
public:
    SessionManager(LocalSession                       session,
                   std::shared_ptr<CommandDispatcher> dispatcher,
                   ApplicationEvents                 &events);

    // Returns true when stopped by an event, false on error.
    bool run();

private:
    void process(LocalSession &session, short revents);
    bool stop_requested();

    std::vector<LocalSession>          sessions;
    std::shared_ptr<CommandDispatcher> dispatcher;
    ApplicationEvents                 &events;
};
