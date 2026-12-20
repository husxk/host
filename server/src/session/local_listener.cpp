#include "session/local_listener.h"

#include <cerrno>
#include <cstring>
#include <system_error>
#include <utility>

#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "logger.h"
#include "session/local_session.h"

namespace
{

constexpr mode_t socket_mode = 0660;

bool make_address(const std::filesystem::path &path, sockaddr_un &addr)
{
    if (path.native().size() >= sizeof(addr.sun_path))
    {
        Logger::error("local_listener: socket path too long: %s", path.c_str());
        return false;
    }

    std::memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    std::memcpy(addr.sun_path, path.c_str(), path.native().size());

    return true;
}

bool remove_stale_socket(const std::filesystem::path &path, const sockaddr_un &addr)
{
    std::error_code                    ec;
    const std::filesystem::file_status status = std::filesystem::symlink_status(path, ec);

    if (!std::filesystem::exists(status))
    {
        return true;
    }

    if (!std::filesystem::is_socket(status))
    {
        Logger::error("local_listener: %s exists and is not a socket", path.c_str());
        return false;
    }

    const int  fd        = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    const bool connected = fd >= 0 && ::connect(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)) == 0;
    const int  error     = errno;

    if (fd >= 0)
    {
        ::close(fd);
    }

    if (connected)
    {
        Logger::error("local_listener: %s is in use by another server", path.c_str());
        return false;
    }

    if (error != ECONNREFUSED)
    {
        Logger::error("local_listener: probe %s: %s", path.c_str(), std::strerror(error));
        return false;
    }

    return std::filesystem::remove(path, ec);
}

} // namespace

std::optional<LocalListener> LocalListener::open(const Path &socket_path)
{
    sockaddr_un addr;

    if (!make_address(socket_path, addr) || !remove_stale_socket(socket_path, addr))
    {
        return std::nullopt;
    }

    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);

    if (fd < 0)
    {
        Logger::error("local_listener: socket: %s", std::strerror(errno));
        return std::nullopt;
    }

    LocalListener listener(fd, socket_path);

    if (::bind(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)) != 0)
    {
        Logger::error("local_listener: bind %s: %s", socket_path.c_str(), std::strerror(errno));
        listener.socket_path.clear();
        return std::nullopt;
    }

    if (::chmod(socket_path.c_str(), socket_mode) != 0 || ::listen(fd, SOMAXCONN) != 0)
    {
        Logger::error("local_listener: listen %s: %s", socket_path.c_str(), std::strerror(errno));
        return std::nullopt;
    }

    return listener;
}

LocalListener::LocalListener(int listen_fd, Path socket_path)
    : listen_fd(listen_fd)
    , socket_path(std::move(socket_path))
{
}

LocalListener::LocalListener(LocalListener &&other) noexcept
    : listen_fd(std::exchange(other.listen_fd, -1))
    , socket_path(std::move(other.socket_path))
{
    other.socket_path.clear();
}

LocalListener::~LocalListener()
{
    if (this->listen_fd >= 0)
    {
        ::close(this->listen_fd);
    }

    if (!this->socket_path.empty())
    {
        ::unlink(this->socket_path.c_str());
    }
}

int LocalListener::fd() const
{
    return this->listen_fd;
}

std::unique_ptr<Session> LocalListener::accept(std::shared_ptr<CommandDispatcher> dispatcher)
{
    const int fd = ::accept4(this->listen_fd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);

    if (fd < 0)
    {
        if (errno != EAGAIN && errno != EWOULDBLOCK)
        {
            Logger::error("local_listener: accept: %s", std::strerror(errno));
        }

        return nullptr;
    }

    Logger::info("local_listener: client connected");

    return std::make_unique<LocalSession>(fd, std::move(dispatcher));
}
