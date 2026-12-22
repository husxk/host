#include "client.h"

#include <unistd.h>

Client::Client(int client_fd)
    : client_fd(client_fd)
{
}

Client::~Client()
{
    if (this->client_fd >= 0)
    {
        ::close(this->client_fd);
    }
}

int Client::fd() const
{
    return this->client_fd;
}
