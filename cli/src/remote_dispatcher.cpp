#include "remote_dispatcher.h"

#include <utility>
#include <vector>

#include "logger.h"
#include "message.h"

RemoteDispatcher::RemoteDispatcher(std::unique_ptr<Client> client)
    : client(std::move(client))
{
}

std::optional<Response> RemoteDispatcher::dispatch(const Command &command)
{
    if (!this->send(encode_request(command)))
    {
        return std::nullopt;
    }

    const std::optional<Frame> frame = this->receive();

    if (!frame)
    {
        return std::nullopt;
    }

    std::optional<Response> response = decode_response(*frame);

    if (!response)
    {
        Logger::error("remote_dispatcher: invalid response");
    }

    return response;
}

bool RemoteDispatcher::send(const Frame &frame)
{
    const std::optional<std::vector<char>> bytes = encode_frame(frame);

    if (!bytes)
    {
        Logger::error("remote_dispatcher: request too large");
        return false;
    }

    const char *data = bytes->data();
    std::size_t n    = bytes->size();

    while (n > 0)
    {
        const IoResult result = this->client->write(data, n);

        if (result.status != IoStatus::Ok)
        {
            Logger::error("remote_dispatcher: send failed");
            return false;
        }

        data += result.n;
        n -= result.n;
    }

    return true;
}

std::optional<Frame> RemoteDispatcher::receive()
{
    Frame frame;
    char  buf[4096];

    while (true)
    {
        const FrameDecoder::Status status = this->decoder.next(frame);

        if (status == FrameDecoder::Status::Ready)
        {
            return frame;
        }

        if (status == FrameDecoder::Status::TooLarge)
        {
            Logger::error("remote_dispatcher: response too large");
            return std::nullopt;
        }

        const IoResult result = this->client->read(buf, sizeof(buf));

        if (result.status != IoStatus::Ok)
        {
            Logger::error("remote_dispatcher: receive failed");
            return std::nullopt;
        }

        this->decoder.feed(buf, result.n);
    }
}
