#include "session/tcp_listener.h"

#include <cerrno>
#include <cstring>
#include <string>
#include <utility>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "logger.h"
#include "session/remote_session.h"

namespace
{

std::string peer_name(const sockaddr_in &addr)
{
    char host[INET_ADDRSTRLEN];

    if (::inet_ntop(AF_INET, &addr.sin_addr, host, sizeof(host)) == nullptr)
    {
        return "unknown";
    }

    return std::string(host) + ":" + std::to_string(ntohs(addr.sin_port));
}

} // namespace

std::optional<TcpListener> TcpListener::open(const std::string &address, std::uint16_t port)
{
    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);

    if (::inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1)
    {
        Logger::error("tcp_listener: invalid IPv4 address: %s", address.c_str());
        return std::nullopt;
    }

    const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);

    if (fd < 0)
    {
        Logger::error("tcp_listener: socket: %s", std::strerror(errno));
        return std::nullopt;
    }

    TcpListener listener(fd);
    const int   reuse = 1;

    if (::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) != 0
        || ::bind(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)) != 0
        || ::listen(fd, SOMAXCONN) != 0)
    {
        Logger::error("tcp_listener: listen %s:%u: %s", address.c_str(), port, std::strerror(errno));
        return std::nullopt;
    }

    Logger::info("tcp_listener: listening on %s:%u", address.c_str(), listener.port());

    return listener;
}

TcpListener::TcpListener(int listen_fd)
    : listen_fd(listen_fd)
{
}

TcpListener::TcpListener(TcpListener &&other) noexcept
    : listen_fd(std::exchange(other.listen_fd, -1))
{
}

TcpListener::~TcpListener()
{
    if (this->listen_fd >= 0)
    {
        ::close(this->listen_fd);
    }
}

int TcpListener::fd() const
{
    return this->listen_fd;
}

std::uint16_t TcpListener::port() const
{
    sockaddr_in addr {};
    socklen_t   len = sizeof(addr);

    if (::getsockname(this->listen_fd, reinterpret_cast<sockaddr *>(&addr), &len) != 0)
    {
        return 0;
    }

    return ntohs(addr.sin_port);
}

std::unique_ptr<Session> TcpListener::accept(std::shared_ptr<CommandDispatcher> dispatcher)
{
    sockaddr_in addr {};
    socklen_t   len = sizeof(addr);
    const int   fd  = ::accept4(this->listen_fd, reinterpret_cast<sockaddr *>(&addr), &len,
                                SOCK_NONBLOCK | SOCK_CLOEXEC);

    if (fd < 0)
    {
        if (errno != EAGAIN && errno != EWOULDBLOCK)
        {
            Logger::error("tcp_listener: accept: %s", std::strerror(errno));
        }

        return nullptr;
    }

    Logger::info("tcp_listener: client connected from %s", peer_name(addr).c_str());

    return std::make_unique<RemoteSession>(fd, std::move(dispatcher));
}
