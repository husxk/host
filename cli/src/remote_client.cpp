#include "remote_client.h"

#include <cerrno>
#include <cstring>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>

#include "logger.h"

namespace
{

int wait_connected(int fd, int timeout_ms)
{
    pollfd    pfd {fd, POLLOUT, 0};
    const int ready = ::poll(&pfd, 1, timeout_ms);

    if (ready < 0)
    {
        return errno;
    }

    if (ready == 0)
    {
        return ETIMEDOUT;
    }

    int       error = 0;
    socklen_t len   = sizeof(error);

    if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &len) != 0)
    {
        return errno;
    }

    return error;
}

} // namespace

std::unique_ptr<RemoteClient> RemoteClient::connect(const std::string &address, std::uint16_t port)
{
    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);

    if (::inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1)
    {
        Logger::error("remote_client: invalid IPv4 address: %s", address.c_str());
        return nullptr;
    }

    const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);

    if (fd < 0)
    {
        Logger::error("remote_client: socket: %s", std::strerror(errno));
        return nullptr;
    }

    std::unique_ptr<RemoteClient> client(new RemoteClient(fd));
    int                           error = 0;

    if (::connect(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)) != 0)
    {
        error = errno == EINPROGRESS ? wait_connected(fd, RemoteClient::connect_timeout_ms) : errno;
    }

    if (error != 0)
    {
        Logger::error("remote_client: connect %s:%u: %s", address.c_str(), port, std::strerror(error));
        return nullptr;
    }

    const int flags = ::fcntl(fd, F_GETFL);

    if (flags < 0 || ::fcntl(fd, F_SETFL, flags & ~O_NONBLOCK) != 0)
    {
        Logger::error("remote_client: fcntl: %s", std::strerror(errno));
        return nullptr;
    }

    Logger::info("remote_client: connected to %s:%u", address.c_str(), port);

    return client;
}

RemoteClient::RemoteClient(int fd)
    : Client(fd)
{
}

IoResult RemoteClient::read(char *buf, std::size_t max)
{
    return socket_read(this->fd(), buf, max);
}

IoResult RemoteClient::write(const char *data, std::size_t n)
{
    return socket_write(this->fd(), data, n);
}
