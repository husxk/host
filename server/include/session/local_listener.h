#pragma once

#include <filesystem>
#include <memory>

#include "command/command_dispatcher.h"
#include "session/listener.h"
#include "session/session.h"

class LocalListener : public Listener
{
public:
    using Path = std::filesystem::path;

    static std::unique_ptr<LocalListener> open(const Path &socket_path);

    ~LocalListener() override;

    std::unique_ptr<Session> accept(std::shared_ptr<CommandDispatcher> dispatcher) override;

private:
    LocalListener(int listen_fd, Path socket_path);

    Path socket_path;
};
