#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "application_events.h"
#include "command/command_dispatcher.h"
#include "session/local_listener.h"
#include "session/local_session.h"

class SessionManager
{
public:
    SessionManager(LocalListener                      listener,
                   std::shared_ptr<CommandDispatcher> dispatcher,
                   ApplicationEvents                 &events);

    // Returns true when stopped by an event, false on error.
    bool run();

private:
    static constexpr std::size_t max_sessions = 2;

    void accept();
    void process(LocalSession &session, short revents);
    bool stop_requested();

    LocalListener                      listener;
    std::vector<LocalSession>          sessions;
    std::shared_ptr<CommandDispatcher> dispatcher;
    ApplicationEvents                 &events;
};
