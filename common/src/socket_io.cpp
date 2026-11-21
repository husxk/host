#include "socket_io.h"

#include <cerrno>
#include <cstring>

#include <sys/socket.h>
#include <sys/types.h>

#include "logger.h"

namespace
{

IoResult failure(const char *op, int error)
{
    if (error == EAGAIN || error == EWOULDBLOCK)
    {
        return {IoStatus::WouldBlock, 0};
    }

    if (error == EPIPE || error == ECONNRESET)
    {
        return {IoStatus::Closed, 0};
    }

    Logger::error("socket_io: %s: %s", op, std::strerror(error));

    return {IoStatus::Error, 0};
}

} // namespace

IoResult socket_read(int fd, char *buf, std::size_t max)
{
    if (max == 0)
    {
        return {IoStatus::Ok, 0};
    }

    ssize_t n;

    do
    {
        n = ::recv(fd, buf, max, 0);
    } while (n < 0 && errno == EINTR);

    if (n < 0)
    {
        return failure("read", errno);
    }

    if (n == 0)
    {
        return {IoStatus::Closed, 0};
    }

    return {IoStatus::Ok, static_cast<std::size_t>(n)};
}

IoResult socket_write(int fd, const char *data, std::size_t n)
{
    ssize_t sent;

    do
    {
        sent = ::send(fd, data, n, MSG_NOSIGNAL);
    } while (sent < 0 && errno == EINTR);

    if (sent < 0)
    {
        return failure("write", errno);
    }

    return {IoStatus::Ok, static_cast<std::size_t>(sent)};
}
