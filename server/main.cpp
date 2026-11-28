#include <cstdio>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "command/command_dispatcher.h"
#include "config.h"
#include "frame.h"
#include "logger.h"
#include "message.h"
#include "options.h"
#include "session/local_session.h"
#include "storage/file_tree.h"

namespace
{

constexpr const char default_config_path[] = "/etc/hostfs/hostfsd.json";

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

Response handle(const Frame &frame, CommandDispatcher &dispatcher)
{
    const std::optional<Command> request = decode_request(frame);

    if (!request)
    {
        Logger::warn("hostfsd: invalid request");
        return Response {Response::Status::Invalid};
    }

    return dispatcher.dispatch(*request);
}

std::vector<char> encode(const Response &response)
{
    std::optional<std::vector<char>> bytes = encode_frame(encode_response(response));

    if (!bytes)
    {
        Logger::warn("hostfsd: %s response too large", response.cmd.c_str());
        bytes = encode_frame(encode_response(Response {Response::Status::Failed, {}, {}, response.cmd}));
    }

    return std::move(*bytes);
}

void serve(LocalSession &session, CommandDispatcher &dispatcher)
{
    FrameDecoder decoder;
    Frame        frame;
    char         buf[4096];

    while (session.wait(-1))
    {
        const IoResult result = session.read(buf, sizeof(buf));

        if (result.status == IoStatus::WouldBlock)
        {
            continue;
        }

        if (result.status != IoStatus::Ok)
        {
            return;
        }

        decoder.feed(buf, result.n);

        while (true)
        {
            const FrameDecoder::Status status = decoder.next(frame);

            if (status == FrameDecoder::Status::Incomplete)
            {
                break;
            }

            if (status == FrameDecoder::Status::TooLarge)
            {
                Logger::error("hostfsd: frame too large, closing connection");
                return;
            }

            const std::vector<char> bytes = encode(handle(frame, dispatcher));

            if (!write_all(session, bytes.data(), bytes.size()))
            {
                return;
            }
        }
    }
}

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

    while (session->wait_and_accept())
    {
        serve(*session, *dispatcher);
        session->disconnect();
    }

    return 1;
}
