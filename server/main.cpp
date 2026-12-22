#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>

#include <signal.h>

#include "application_events.h"
#include "command/command_dispatcher.h"
#include "config.h"
#include "logger.h"
#include "options.h"
#include "session/local_listener.h"
#include "session/session_manager.h"
#include "session/tcp_listener.h"
#include "storage/file_tree.h"

namespace
{

constexpr const char default_config_path[] = HOSTFS_CONFIG_DIR "/hostfsd.json";

constexpr int stop_signals[] = {SIGINT, SIGTERM};

ApplicationEvents *signal_events = nullptr;

void on_stop_signal(int)
{
    signal_events->post(ApplicationEvents::Event::Stop);
}

class StopSignalGuard
{
public:
    explicit StopSignalGuard(ApplicationEvents &events)
    {
        signal_events = &events;

        struct sigaction action {};

        action.sa_handler = on_stop_signal;
        action.sa_flags   = SA_RESTART;
        sigemptyset(&action.sa_mask);

        for (std::size_t i = 0; i < std::size(stop_signals); ++i)
        {
            if (::sigaction(stop_signals[i], &action, &this->old_actions[i]) != 0)
            {
                Logger::error("hostfsd: sigaction: %s", std::strerror(errno));
                return;
            }

            ++this->installed;
        }
    }

    StopSignalGuard(const StopSignalGuard &)            = delete;
    StopSignalGuard &operator=(const StopSignalGuard &) = delete;

    ~StopSignalGuard()
    {
        for (std::size_t i = 0; i < this->installed; ++i)
        {
            ::sigaction(stop_signals[i], &this->old_actions[i], nullptr);
        }

        signal_events = nullptr;
    }

    bool ok() const
    {
        return this->installed == std::size(stop_signals);
    }

private:
    struct sigaction old_actions[std::size(stop_signals)] {};
    std::size_t      installed = 0;
};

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

    std::optional<ApplicationEvents> events = ApplicationEvents::open();

    if (!events)
    {
        return 1;
    }

    const StopSignalGuard stop_signal_guard(*events);

    if (!stop_signal_guard.ok())
    {
        return 1;
    }

    std::unique_ptr<LocalListener> local_listener = LocalListener::open(config.get_socket_path());

    if (!local_listener)
    {
        return 1;
    }

    std::unique_ptr<TcpListener> tcp_listener = TcpListener::open(config.get_tcp_address(), config.get_tcp_port());

    if (!tcp_listener)
    {
        return 1;
    }

    auto tree       = std::make_shared<FileTree>(config.get_root_path());
    auto dispatcher = std::make_shared<CommandDispatcher>(tree);

    SessionManager manager(dispatcher, *events);

    manager.add_listener(std::move(local_listener));
    manager.add_listener(std::move(tcp_listener));

    return manager.run() ? 0 : 1;
}
