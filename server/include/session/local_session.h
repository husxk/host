#pragma once

#include <filesystem>
#include <optional>
#include <vector>

#include "frame.h"
#include "socket_io.h"

class LocalSession
{
public:
    using Path = std::filesystem::path;

    static std::optional<LocalSession> open(const Path &socket_path);

    LocalSession(const LocalSession &)            = delete;
    LocalSession &operator=(const LocalSession &) = delete;
    LocalSession(LocalSession &&other) noexcept;
    LocalSession &operator=(LocalSession &&)      = delete;
    ~LocalSession();

    void disconnect();
    bool connected() const;

    int fd() const;

    short events() const;

    void                 on_readable();
    std::optional<Frame> next_frame();

    bool send(const Frame &frame);
    void on_writable();
    bool has_pending_output() const;

private:
    LocalSession(int listen_fd, Path socket_path);

    bool     accept();
    IoResult read(char *buf, std::size_t max);
    IoResult write(const char *data, std::size_t n);
    bool     flush();

    static constexpr std::size_t read_chunk_size = 4096;

    int          listen_fd = -1;
    int          client_fd = -1;
    Path         socket_path;
    FrameDecoder decoder;

    std::vector<char> out_buffer;
    std::size_t       out_sent = 0;
};
