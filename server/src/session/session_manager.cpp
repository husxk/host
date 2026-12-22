#include "session/session_manager.h"

#include <cassert>
#include <cerrno>
#include <cstring>
#include <optional>
#include <utility>
#include <vector>

#include <poll.h>

#include "logger.h"

SessionManager::SessionManager(std::shared_ptr<CommandDispatcher> dispatcher, ApplicationEvents &events)
    : dispatcher(std::move(dispatcher))
    , events(events)
{
    assert(this->dispatcher);
}

void SessionManager::add_listener(std::unique_ptr<Listener> listener)
{
    assert(listener);

    this->listeners.push_back(std::move(listener));
}

bool SessionManager::run()
{
    std::vector<pollfd> fds;

    while (true)
    {
        const std::size_t session_count  = this->sessions.size();
        const std::size_t listener_count = this->listeners.size();
        const std::size_t events_index   = session_count + listener_count;

        fds.resize(events_index + 1);

        for (std::size_t i = 0; i < session_count; ++i)
        {
            fds[i] = {this->sessions[i]->fd(), this->sessions[i]->events(), 0};
        }

        for (std::size_t i = 0; i < listener_count; ++i)
        {
            fds[session_count + i] = {this->listeners[i]->fd(), POLLIN, 0};
        }

        fds[events_index] = {this->events.read_fd(), POLLIN, 0};

        if (::poll(fds.data(), fds.size(), -1) < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }

            Logger::error("session_manager: poll: %s", std::strerror(errno));
            return false;
        }

        if (fds[events_index].revents != 0 && this->stop_requested())
        {
            Logger::info("session_manager: stopping");
            return true;
        }

        for (std::size_t i = 0; i < session_count; ++i)
        {
            if (fds[i].revents != 0)
            {
                this->process(*this->sessions[i], fds[i].revents);
            }
        }

        std::erase_if(this->sessions, [](const std::unique_ptr<Session> &session) { return !session->connected(); });

        for (std::size_t i = 0; i < listener_count; ++i)
        {
            if (fds[session_count + i].revents != 0)
            {
                this->accept(*this->listeners[i]);
            }
        }
    }
}

void SessionManager::accept(Listener &listener)
{
    std::unique_ptr<Session> session = listener.accept(this->dispatcher);

    if (session)
    {
        this->sessions.push_back(std::move(session));
    }
}

bool SessionManager::stop_requested()
{
    bool stop = false;

    while (const std::optional<ApplicationEvents::Event> event = this->events.next())
    {
        if (*event == ApplicationEvents::Event::Stop)
        {
            stop = true;
        }
    }

    return stop;
}

void SessionManager::process(Session &session, short revents)
{
    session.handle(revents);
}
