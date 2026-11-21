#include <cstdio>
#include <iostream>
#include <optional>
#include <string>

#include "client_config.h"
#include "local_client.h"
#include "logger.h"

namespace
{

bool write_all(LocalClient &client, const char *data, std::size_t n)
{
    while (n > 0)
    {
        const IoResult result = client.write(data, n);

        if (result.status != IoStatus::Ok)
        {
            return false;
        }

        data += result.n;
        n -= result.n;
    }

    return true;
}

bool read_exact(LocalClient &client, char *buf, std::size_t n)
{
    while (n > 0)
    {
        const IoResult result = client.read(buf, n);

        if (result.status != IoStatus::Ok)
        {
            return false;
        }

        buf += result.n;
        n -= result.n;
    }

    return true;
}

} // namespace

int main()
{
    if (!Logger::init())
    {
        std::fprintf(stderr, "host-cli: failed to initialize logging\n");
        return 1;
    }

    ClientConfig config;

    if (!config.load("./cli.json"))
    {
        return 1;
    }

    std::optional<LocalClient> client = LocalClient::connect(config.get_socket_path());

    if (!client)
    {
        return 1;
    }

    std::string line;

    while (std::getline(std::cin, line))
    {
        line += '\n';

        std::string reply(line.size(), '\0');

        if (!write_all(*client, line.data(), line.size()) || !read_exact(*client, reply.data(), reply.size()))
        {
            Logger::error("host-cli: server disconnected");
            return 1;
        }

        std::fputs(reply.c_str(), stdout);
    }

    return 0;
}
