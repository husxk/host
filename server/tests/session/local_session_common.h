#pragma once

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "command/command_dispatcher.h"
#include "common/temp_dir_test.h"
#include "frame.h"
#include "message.h"
#include "session/local_listener.h"
#include "session/session.h"
#include "storage/file_tree.h"

class LocalSocketTest : public TempDirTest
{
protected:
    static constexpr int wait_timeout_ms = 1000;

    void SetUp() override
    {
        TempDirTest::SetUp();

        std::filesystem::create_directories(this->root_path);

        this->dispatcher = std::make_shared<CommandDispatcher>(std::make_shared<FileTree>(this->root_path));
    }

    void TearDown() override
    {
        for (const int fd : this->client_fds)
        {
            if (fd >= 0)
            {
                ::close(fd);
            }
        }

        TempDirTest::TearDown();
    }

    int connect_client()
    {
        sockaddr_un addr {};
        addr.sun_family = AF_UNIX;
        std::strncpy(addr.sun_path, this->socket_path.c_str(), sizeof(addr.sun_path) - 1);

        const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);

        EXPECT_GE(fd, 0);
        EXPECT_EQ(::connect(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)), 0);

        this->client_fds.push_back(fd);

        return fd;
    }

    void close_client(int fd)
    {
        for (int &client : this->client_fds)
        {
            if (client == fd)
            {
                ::close(client);
                client = -1;
            }
        }
    }

    static bool wait_ready(int fd, short events)
    {
        pollfd pfd {fd, events, 0};

        return ::poll(&pfd, 1, wait_timeout_ms) > 0;
    }

    static void send_raw(int fd, const std::vector<char> &bytes)
    {
        ASSERT_EQ(::send(fd, bytes.data(), bytes.size(), MSG_NOSIGNAL), static_cast<ssize_t>(bytes.size()));
    }

    static std::vector<char> frame_bytes(const Frame &frame)
    {
        const std::optional<std::vector<char>> bytes = encode_frame(frame);

        EXPECT_TRUE(bytes.has_value());

        return bytes.value_or(std::vector<char> {});
    }

    static std::vector<char> request_bytes(const Command &command)
    {
        return frame_bytes(encode_request(command));
    }

    static bool has_data(int fd)
    {
        char buf;

        return ::recv(fd, &buf, sizeof(buf), MSG_DONTWAIT | MSG_PEEK) > 0;
    }

    int connect_tcp(std::uint16_t port)
    {
        sockaddr_in addr {};
        addr.sin_family      = AF_INET;
        addr.sin_port        = htons(port);
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

        const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);

        EXPECT_GE(fd, 0);
        EXPECT_EQ(::connect(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)), 0);

        this->client_fds.push_back(fd);

        return fd;
    }

    static void pump(Session &session)
    {
        pollfd pfd {session.fd(), session.events(), 0};

        ASSERT_GT(::poll(&pfd, 1, wait_timeout_ms), 0);
        session.handle(pfd.revents);
    }

    // Drives the session until the client has received count responses.
    static std::vector<Response> pump_responses(Session &session, int client, std::size_t count)
    {
        FrameDecoder          decoder;
        std::vector<Response> responses;
        char                  buf[4096];

        while (responses.size() < count)
        {
            Frame frame;

            if (decoder.next(frame) == FrameDecoder::Status::Ready)
            {
                const std::optional<Response> response = decode_response(frame);

                EXPECT_TRUE(response.has_value());
                responses.push_back(response.value_or(Response {Response::Status::Invalid}));
                continue;
            }

            pollfd fds[] {{session.fd(), session.events(), 0}, {client, POLLIN, 0}};

            if (::poll(fds, 2, wait_timeout_ms) <= 0)
            {
                ADD_FAILURE() << "timed out waiting for response " << responses.size();
                break;
            }

            if (fds[0].revents != 0)
            {
                session.handle(fds[0].revents);
            }

            if (fds[1].revents & POLLIN)
            {
                const ssize_t n = ::recv(client, buf, sizeof(buf), MSG_DONTWAIT);

                if (n <= 0)
                {
                    ADD_FAILURE() << "client connection closed";
                    break;
                }

                decoder.feed(buf, static_cast<std::size_t>(n));
            }
        }

        return responses;
    }

    std::filesystem::path              socket_path = this->path("s.sock");
    std::filesystem::path              root_path   = this->path("root");
    std::shared_ptr<CommandDispatcher> dispatcher;
    std::vector<int>                   client_fds;
};

class LocalSessionTest : public LocalSocketTest
{
protected:
    void SetUp() override
    {
        LocalSocketTest::SetUp();

        this->listener = LocalListener::open(this->socket_path);

        ASSERT_NE(this->listener, nullptr);

        this->client = this->connect_client();

        this->session = this->accept_session();

        ASSERT_NE(this->session, nullptr);
    }

    void TearDown() override
    {
        this->session.reset();
        this->listener.reset();

        LocalSocketTest::TearDown();
    }

    std::unique_ptr<Session> accept_session()
    {
        if (!wait_ready(this->listener->fd(), POLLIN))
        {
            return nullptr;
        }

        return this->listener->accept(this->dispatcher);
    }

    std::unique_ptr<LocalListener> listener;
    std::unique_ptr<Session>       session;
    int                            client = -1;
};
