#include <cstdio>
#include <memory>
#include <optional>

#include "command/command_dispatcher.h"
#include "config.h"
#include "interface/cli.h"
#include "logger.h"
#include "session/local_session.h"
#include "storage/file_tree.h"

namespace
{

bool write_all(LocalSession &session, const char *data, std::size_t n)
{
    while (n > 0)
    {
        const IoResult result = session.write(data, n);

        if (result.status == IoStatus::WouldBlock)
        {
            continue;
        }

        if (result.status != IoStatus::Ok)
        {
            return false;
        }

        data += result.n;
        n -= result.n;
    }

    return true;
}

void echo(LocalSession &session)
{
    char buf[4096];

    while (session.wait(-1))
    {
        const IoResult result = session.read(buf, sizeof(buf));

        if (result.status == IoStatus::WouldBlock)
        {
            continue;
        }

        if (result.status != IoStatus::Ok || !write_all(session, buf, result.n))
        {
            return;
        }
    }
}

} // namespace

int main()
{
    if (!Logger::init())
    {
        std::fprintf(stderr, "host: failed to initialize logging\n");
        return 1;
    }

    Config config;

    if (!config.load("./config.json"))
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
    Cli  cli(dispatcher);

// cli.run();

    while (session->wait_and_accept())
    {
        echo(*session);
        session->disconnect();
    }

    return 1;
}
