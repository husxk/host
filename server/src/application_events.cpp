#include "application_events.h"

#include <cerrno>
#include <cstring>
#include <utility>

#include <fcntl.h>
#include <unistd.h>

#include "logger.h"

std::optional<ApplicationEvents> ApplicationEvents::open()
{
    int fds[2];

    if (::pipe2(fds, O_NONBLOCK | O_CLOEXEC) != 0)
    {
        Logger::error("application_events: pipe: %s", std::strerror(errno));
        return std::nullopt;
    }

    return ApplicationEvents(fds[0], fds[1]);
}

ApplicationEvents::ApplicationEvents(int read_end, int write_end)
    : read_end(read_end)
    , write_end(write_end)
{
}

ApplicationEvents::ApplicationEvents(ApplicationEvents &&other) noexcept
    : read_end(std::exchange(other.read_end, -1))
    , write_end(std::exchange(other.write_end, -1))
{
}

ApplicationEvents::~ApplicationEvents()
{
    for (const int fd : {this->read_end, this->write_end})
    {
        if (fd >= 0)
        {
            ::close(fd);
        }
    }
}

int ApplicationEvents::read_fd() const
{
    return this->read_end;
}

void ApplicationEvents::post(Event event)
{
    const int           saved_errno = errno;
    const unsigned char code        = static_cast<unsigned char>(event);
    ssize_t             n;

    // A full pipe drops the event; there is no safe way to report it from a signal handler.
    do
    {
        n = ::write(this->write_end, &code, sizeof(code));
    } while (n < 0 && errno == EINTR);

    errno = saved_errno;
}

std::optional<ApplicationEvents::Event> ApplicationEvents::next()
{
    unsigned char code;
    ssize_t       n;

    do
    {
        n = ::read(this->read_end, &code, sizeof(code));
    } while (n < 0 && errno == EINTR);

    if (n != sizeof(code))
    {
        return std::nullopt;
    }

    return static_cast<Event>(code);
}
