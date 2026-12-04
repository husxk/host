#include "session/session_manager.h"

#include <cassert>
#include <cerrno>
#include <cstring>
#include <optional>
#include <utility>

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

SessionManager::SessionManager(LocalSession                       session,
                               std::shared_ptr<CommandDispatcher> dispatcher,
                               ApplicationEvents                 &events)
    : dispatcher(std::move(dispatcher))
    , events(events)
{
    assert(this->dispatcher);

    this->sessions.push_back(std::move(session));
}

bool SessionManager::run()
{
    const std::size_t   events_index = this->sessions.size();
    std::vector<pollfd> fds(events_index + 1);

    while (true)
    {
        for (std::size_t i = 0; i < events_index; ++i)
        {
            fds[i] = {this->sessions[i].fd(), this->sessions[i].events(), 0};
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

        for (std::size_t i = 0; i < events_index; ++i)
        {
            if (fds[i].revents != 0)
            {
                this->process(this->sessions[i], fds[i].revents);
            }
        }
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
