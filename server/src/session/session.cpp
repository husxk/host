#include "session/session.h"

#include <utility>

#include <poll.h>
#include <unistd.h>

#include "logger.h"
#include "message.h"

Session::Session(int client_fd, std::shared_ptr<CommandDispatcher> dispatcher)
    : client_fd(client_fd)
    , dispatcher(std::move(dispatcher))
{
}

Session::Session(Session &&other) noexcept
    : client_fd(std::exchange(other.client_fd, -1))
    , dispatcher(std::move(other.dispatcher))
    , decoder(std::move(other.decoder))
    , out_buffer(std::move(other.out_buffer))
    , out_sent(std::exchange(other.out_sent, 0))
{
}

Session &Session::operator=(Session &&other) noexcept
{
    if (this != &other)
    {
        this->disconnect();

        this->client_fd  = std::exchange(other.client_fd, -1);
        this->dispatcher = std::move(other.dispatcher);
        this->decoder    = std::move(other.decoder);
        this->out_buffer = std::move(other.out_buffer);
        this->out_sent   = std::exchange(other.out_sent, 0);
    }

    return *this;
}

Session::~Session()
{
    this->disconnect();
}

void Session::disconnect()
{
    if (this->client_fd >= 0)
    {
        ::close(this->client_fd);
        this->client_fd = -1;
        this->decoder   = FrameDecoder {};
        this->out_buffer.clear();
        this->out_sent = 0;

        Logger::info("session: client disconnected");
    }
}

bool Session::connected() const
{
    return this->client_fd >= 0;
}

int Session::fd() const
{
    return this->client_fd;
}

short Session::events() const
{
    return this->has_pending_output() ? POLLOUT : POLLIN;
}

void Session::handle(short revents)
{
    if (this->connected() && (revents & POLLOUT))
    {
        this->on_writable();
    }

    if (this->connected() && (revents & (POLLIN | POLLHUP | POLLERR)))
    {
        this->on_readable();
    }

    while (!this->has_pending_output())
    {
        const std::optional<Frame> request = this->next_frame();

        if (!request)
        {
            break;
        }

        this->send(this->handle_request(*request));
    }
}

void Session::on_readable()
{
    char           buf[Session::read_chunk_size];
    const IoResult result = this->read(buf, sizeof(buf));

    if (result.status == IoStatus::Ok)
    {
        this->decoder.feed(buf, result.n);
    }
    else if (result.status != IoStatus::WouldBlock)
    {
        this->disconnect();
    }
}

std::optional<Frame> Session::next_frame()
{
    if (!this->connected())
    {
        return std::nullopt;
    }

    Frame frame;

    switch (this->decoder.next(frame))
    {
    case FrameDecoder::Status::Ready:
        return frame;

    case FrameDecoder::Status::Incomplete:
        return std::nullopt;

    case FrameDecoder::Status::TooLarge:
        Logger::error("session: frame too large, closing connection");
        this->disconnect();
        return std::nullopt;
    }

    return std::nullopt;
}

Frame Session::handle_request(const Frame &request)
{
    const std::optional<Command> command = decode_request(request);

    if (!command)
    {
        Logger::warn("session: invalid request");
        return encode_response(Response {Response::Status::Invalid});
    }

    const Response response = this->dispatcher->dispatch(*command);
    Frame          frame    = encode_response(response);

    if (!frame_fits(frame))
    {
        Logger::warn("session: %s response too large", response.cmd.c_str());
        frame = encode_response(Response {Response::Status::Failed, {}, {}, response.cmd});
    }

    return frame;
}

bool Session::send(const Frame &frame)
{
    if (!this->connected())
    {
        return false;
    }

    const std::optional<std::vector<char>> bytes = encode_frame(frame);

    if (!bytes)
    {
        Logger::error("session: frame too large to send");
        return false;
    }

    this->out_buffer.insert(this->out_buffer.end(), bytes->begin(), bytes->end());

    return this->flush();
}

void Session::on_writable()
{
    this->flush();
}

bool Session::has_pending_output() const
{
    return this->out_sent < this->out_buffer.size();
}

bool Session::flush()
{
    while (this->has_pending_output())
    {
        const IoResult result = this->write(this->out_buffer.data() + this->out_sent,
                                            this->out_buffer.size() - this->out_sent);

        if (result.status == IoStatus::WouldBlock)
        {
            return true;
        }

        if (result.status != IoStatus::Ok)
        {
            this->disconnect();
            return false;
        }

        this->out_sent += result.n;
    }

    this->out_buffer.clear();
    this->out_sent = 0;

    return true;
}
