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

SessionManager::SessionManager(LocalSession session, std::shared_ptr<CommandDispatcher> dispatcher)
    : dispatcher(std::move(dispatcher))
{
    assert(this->dispatcher);

    this->sessions.push_back(std::move(session));
}

void SessionManager::run()
{
    std::vector<pollfd> fds(this->sessions.size());

    while (true)
    {
        for (std::size_t i = 0; i < this->sessions.size(); ++i)
        {
            fds[i] = {this->sessions[i].fd(), this->sessions[i].events(), 0};
        }

        if (::poll(fds.data(), fds.size(), -1) < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }

            Logger::error("session_manager: poll: %s", std::strerror(errno));
            return;
        }

        for (std::size_t i = 0; i < this->sessions.size(); ++i)
        {
            if (fds[i].revents != 0)
            {
                this->process(this->sessions[i], fds[i].revents);
            }
        }
    }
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
