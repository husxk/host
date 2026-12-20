#include "session/session_manager.h"

#include <cassert>
#include <cerrno>
#include <cstring>
#include <optional>
#include <utility>
#include <vector>

#include <poll.h>

#include "logger.h"

SessionManager::SessionManager(LocalListener                      listener,
                               std::shared_ptr<CommandDispatcher> dispatcher,
                               ApplicationEvents                 &events)
    : listener(std::move(listener))
    , dispatcher(std::move(dispatcher))
    , events(events)
{
    assert(this->dispatcher);
}

bool SessionManager::run()
{
    std::vector<pollfd> fds;

    while (true)
    {
        const std::size_t listener_index = this->sessions.size();
        const std::size_t events_index   = listener_index + 1;

        fds.resize(this->sessions.size() + 2);

        for (std::size_t i = 0; i < listener_index; ++i)
        {
            fds[i] = {this->sessions[i]->fd(), this->sessions[i]->events(), 0};
        }

        fds[listener_index] = {this->listener.fd(), POLLIN, 0};
        fds[events_index]   = {this->events.read_fd(), POLLIN, 0};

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

        for (std::size_t i = 0; i < listener_index; ++i)
        {
            if (fds[i].revents != 0)
            {
                this->process(*this->sessions[i], fds[i].revents);
            }
        }

        std::erase_if(this->sessions, [](const std::unique_ptr<Session> &session) { return !session->connected(); });

        if (fds[listener_index].revents != 0)
        {
            this->accept();
        }
    }
}

void SessionManager::accept()
{
    std::unique_ptr<Session> session = this->listener.accept(this->dispatcher);

    if (!session)
    {
        return;
    }

    if (this->sessions.size() >= SessionManager::max_sessions)
    {
        Logger::warn("session_manager: too many clients, closing connection");
        return;
    }

    this->sessions.push_back(std::move(session));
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
