#include "session/remote_session.h"

#include <utility>

RemoteSession::RemoteSession(int client_fd, std::shared_ptr<CommandDispatcher> dispatcher)
    : Session(client_fd, std::move(dispatcher))
{
}

IoResult RemoteSession::read(char *buf, std::size_t max)
{
    return socket_read(this->fd(), buf, max);
}

IoResult RemoteSession::write(const char *data, std::size_t n)
{
    return socket_write(this->fd(), data, n);
}
