#include <cstdio>
#include <memory>
#include <utility>

#include "cli.h"
#include "client.h"
#include "client_config.h"
#include "client_options.h"
#include "local_client.h"
#include "logger.h"
#include "remote_client.h"
#include "remote_dispatcher.h"

namespace
{

constexpr const char default_config_path[] = HOSTFS_CONFIG_DIR "/hostfs-cli.json";

std::unique_ptr<Client> connect_client(ClientOptions::Mode mode, const ClientConfig &config)
{
    if (mode == ClientOptions::Mode::Local)
    {
        if (!config.get_socket_path())
        {
            Logger::error("hostfs-cli: --local needs \"socket_path\" in config");
            return nullptr;
        }

        return LocalClient::connect(*config.get_socket_path());
    }

    if (!config.get_tcp_address() || !config.get_tcp_port())
    {
        Logger::error("hostfs-cli: --remote needs \"tcp_address\" and \"tcp_port\" in config");
        return nullptr;
    }

    return RemoteClient::connect(*config.get_tcp_address(), *config.get_tcp_port());
}

} // namespace

int main(int argc, char *argv[])
{
    if (!Logger::init())
    {
        std::fprintf(stderr, "hostfs-cli: failed to initialize logging\n");
        return 1;
    }

    ClientOptions options(default_config_path);

    if (!options.parse(argc, argv))
    {
        return 1;
    }

    ClientConfig config;

    if (!config.load(options.get_config_path()))
    {
        return 1;
    }

    std::unique_ptr<Client> client = connect_client(options.get_mode(), config);

    if (!client)
    {
        return 1;
    }

    RemoteDispatcher dispatcher(std::move(client));
    Cli              cli(dispatcher);

    cli.run();

    return 0;
}
