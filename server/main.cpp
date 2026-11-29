#include <cstdio>
#include <memory>
#include <optional>
#include <utility>

#include "command/command_dispatcher.h"
#include "config.h"
#include "logger.h"
#include "options.h"
#include "session/local_session.h"
#include "session/session_manager.h"
#include "storage/file_tree.h"

namespace
{

constexpr const char default_config_path[] = "/etc/hostfs/hostfsd.json";

} // namespace

int main(int argc, char *argv[])
{
    if (!Logger::init())
    {
        std::fprintf(stderr, "hostfsd: failed to initialize logging\n");
        return 1;
    }

    Options options(default_config_path);

    if (!options.parse(argc, argv))
    {
        return 1;
    }

    Config config;

    if (!config.load(options.get_config_path()))
    {
        return 1;
    }

    std::optional<LocalSession> session = LocalSession::open(config.get_socket_path());

    if (!session)
    {
        return 1;
    }

    auto tree       = std::make_shared<FileTree>(config.get_root_path());
    auto dispatcher = std::make_shared<CommandDispatcher>(tree);

    SessionManager manager(std::move(*session), dispatcher);

    manager.run();

    return 1;
}
