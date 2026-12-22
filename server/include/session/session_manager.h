#pragma once

#include <memory>
#include <vector>

#include "application_events.h"
#include "command/command_dispatcher.h"
#include "session/listener.h"
#include "session/session.h"

class SessionManager
{
public:
    SessionManager(std::shared_ptr<CommandDispatcher> dispatcher, ApplicationEvents &events);

    void add_listener(std::unique_ptr<Listener> listener);

    // Returns true when stopped by an event, false on error.
    bool run();

private:
    void accept(Listener &listener);
    void process(Session &session, short revents);
    bool stop_requested();

    std::vector<std::unique_ptr<Listener>> listeners;
    std::vector<std::unique_ptr<Session>>  sessions;
    std::shared_ptr<CommandDispatcher>     dispatcher;
    ApplicationEvents                     &events;
};
