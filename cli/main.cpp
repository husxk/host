#include <cstdio>
#include <optional>
#include <utility>

#include "cli.h"
#include "client_config.h"
#include "local_client.h"
#include "logger.h"
#include "options.h"
#include "remote_dispatcher.h"

namespace
{

constexpr const char default_config_path[] = HOSTFS_CONFIG_DIR "/hostfs-cli.json";

} // namespace

int main(int argc, char *argv[])
{
    if (!Logger::init())
    {
        std::fprintf(stderr, "hostfs-cli: failed to initialize logging\n");
        return 1;
    }

    Options options(default_config_path);

    if (!options.parse(argc, argv))
    {
        return 1;
    }

    ClientConfig config;

    if (!config.load(options.get_config_path()))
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
