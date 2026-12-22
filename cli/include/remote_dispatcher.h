#pragma once

#include <memory>
#include <optional>

#include "client.h"
#include "command.h"
#include "frame.h"
#include "response.h"

class RemoteDispatcher
{
public:
    explicit RemoteDispatcher(std::unique_ptr<Client> client);

    std::optional<Response> dispatch(const Command &command);

private:
    bool                 send(const Frame &frame);
    std::optional<Frame> receive();

    std::unique_ptr<Client> client;
    FrameDecoder            decoder;
};
