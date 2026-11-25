#pragma once

#include <optional>

#include "command.h"
#include "frame.h"
#include "local_client.h"
#include "response.h"

class RemoteDispatcher
{
public:
    explicit RemoteDispatcher(LocalClient client);

    std::optional<Response> dispatch(const Command &command);

private:
    bool                 send(const Frame &frame);
    std::optional<Frame> receive();

    LocalClient  client;
    FrameDecoder decoder;
};
