#include "session/listener.h"

#include <unistd.h>

Listener::Listener(int listen_fd)
    : listen_fd(listen_fd)
{
}

Listener::~Listener()
{
    if (this->listen_fd >= 0)
    {
        ::close(this->listen_fd);
    }
}

int Listener::fd() const
{
    return this->listen_fd;
}
