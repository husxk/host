#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "command/command_dispatcher.h"
#include "frame.h"
#include "socket_io.h"

class LocalSession
{
public:
    LocalSession(int client_fd, std::shared_ptr<CommandDispatcher> dispatcher);

    LocalSession(const LocalSession &)            = delete;
    LocalSession &operator=(const LocalSession &) = delete;
    LocalSession(LocalSession &&other) noexcept;
    LocalSession &operator=(LocalSession &&other) noexcept;
    ~LocalSession();

    void disconnect();
    bool connected() const;

    int fd() const;

    short events() const;
    void  handle(short revents);

private:
    void                 on_readable();
    void                 on_writable();
    std::optional<Frame> next_frame();
    Frame                handle_request(const Frame &request);
    bool                 send(const Frame &frame);
    bool                 has_pending_output() const;
    IoResult             read(char *buf, std::size_t max);
    IoResult             write(const char *data, std::size_t n);
    bool                 flush();

    static constexpr std::size_t read_chunk_size = 4096;

    int                                client_fd = -1;
    std::shared_ptr<CommandDispatcher> dispatcher;
    FrameDecoder                       decoder;

    std::vector<char> out_buffer;
    std::size_t       out_sent = 0;
};
