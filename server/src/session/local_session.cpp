#include "session/local_session.h"

#include <utility>

LocalSession::LocalSession(int client_fd, std::shared_ptr<CommandDispatcher> dispatcher)
    : Session(client_fd, std::move(dispatcher))
{
}

IoResult LocalSession::read(char *buf, std::size_t max)
{
    return socket_read(this->fd(), buf, max);
}

IoResult LocalSession::write(const char *data, std::size_t n)
{
    return socket_write(this->fd(), data, n);
}
