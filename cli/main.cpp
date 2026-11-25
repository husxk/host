#include <cstdio>
#include <optional>
#include <utility>

#include "cli.h"
#include "client_config.h"
#include "local_client.h"
#include "logger.h"
#include "remote_dispatcher.h"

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

    RemoteDispatcher dispatcher(std::move(*client));
    Cli              cli(dispatcher);

    cli.run();

    return 0;
}
