#pragma once

#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "common/temp_dir_test.h"
#include "frame.h"
#include "session/local_listener.h"
#include "session/local_session.h"

class LocalSocketTest : public TempDirTest
{
protected:
    static constexpr int wait_timeout_ms = 1000;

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

    static bool wait_ready(const LocalSession &session)
    {
        return wait_ready(session.fd(), session.events());
    }

    static void pump(LocalSession &session)
    {
        ASSERT_TRUE(wait_ready(session));
        session.on_readable();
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

    std::filesystem::path socket_path = this->path("s.sock");
    std::vector<int>      client_fds;
};

class LocalSessionTest : public LocalSocketTest
{
protected:
    void SetUp() override
    {
        LocalSocketTest::SetUp();

        std::optional<LocalListener> opened = LocalListener::open(this->socket_path);

        ASSERT_TRUE(opened.has_value());
        this->listener.emplace(std::move(*opened));

        this->client = this->connect_client();

        std::optional<LocalSession> accepted = this->accept_session();

        ASSERT_TRUE(accepted.has_value());
        this->session.emplace(std::move(*accepted));
    }

    void TearDown() override
    {
        this->session.reset();
        this->listener.reset();

        LocalSocketTest::TearDown();
    }

    std::optional<LocalSession> accept_session()
    {
        if (!wait_ready(this->listener->fd(), POLLIN))
        {
            return std::nullopt;
        }

        return this->listener->accept();
    }

    std::optional<LocalListener> listener;
    std::optional<LocalSession>  session;
    int                          client = -1;
};
