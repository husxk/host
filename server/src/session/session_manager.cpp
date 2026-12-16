#include "session/session_manager.h"

#include <cassert>
#include <cerrno>
#include <cstring>
#include <optional>
#include <utility>
#include <vector>

#include <poll.h>

#include "logger.h"
#include "message.h"

namespace
{

bool fits(const Frame &frame)
{
    return frame.json.size() <= max_json_size && frame.payload.size() <= max_payload_size;
}

Frame handle(const Frame &request, CommandDispatcher &dispatcher)
{
    const std::optional<Command> command = decode_request(request);

    if (!command)
    {
        Logger::warn("session_manager: invalid request");
        return encode_response(Response {Response::Status::Invalid});
    }

    const Response response = dispatcher.dispatch(*command);
    Frame          frame    = encode_response(response);

    if (!fits(frame))
    {
        Logger::warn("session_manager: %s response too large", response.cmd.c_str());
        frame = encode_response(Response {Response::Status::Failed, {}, {}, response.cmd});
    }

    return frame;
}

} // namespace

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
            fds[i] = {this->sessions[i].fd(), this->sessions[i].events(), 0};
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
                this->process(this->sessions[i], fds[i].revents);
            }
        }

        std::erase_if(this->sessions, [](const LocalSession &session) { return !session.connected(); });

        if (fds[listener_index].revents != 0)
        {
            this->accept();
        }
    }
}

void SessionManager::accept()
{
    std::optional<LocalSession> session = this->listener.accept();

    if (!session)
    {
        return;
    }

    if (this->sessions.size() >= SessionManager::max_sessions)
    {
        Logger::warn("session_manager: too many clients, closing connection");
        return;
    }

    this->sessions.push_back(std::move(*session));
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

void SessionManager::process(LocalSession &session, short revents)
{
    if (revents & POLLOUT)
    {
        session.on_writable();
    }

    if (revents & (POLLIN | POLLHUP | POLLERR))
    {
        session.on_readable();
    }

    while (!session.has_pending_output())
    {
        const std::optional<Frame> request = session.next_frame();

        if (!request)
        {
            break;
        }

        session.send(handle(*request, *this->dispatcher));
    }
}
