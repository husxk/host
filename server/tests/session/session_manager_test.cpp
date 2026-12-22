#include <cstdint>
#include <memory>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <sys/socket.h>
#include <sys/time.h>

#include "application_events.h"
#include "message.h"
#include "session/local_session_common.h"
#include "session/session_manager.h"
#include "session/tcp_listener.h"

namespace
{

const LsCommand ls {""};

void expect_ok(const std::optional<Response> &response)
{
    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->status, Response::Status::Ok);
    EXPECT_EQ(response->cmd, LsCommand::name);
}

} // namespace

class SessionManagerTest : public LocalSocketTest
{
protected:
    void SetUp() override
    {
        LocalSocketTest::SetUp();

        std::optional<ApplicationEvents> opened_events = ApplicationEvents::open();

        ASSERT_TRUE(opened_events.has_value());
        this->events.emplace(std::move(*opened_events));

        std::unique_ptr<LocalListener> listener = LocalListener::open(this->socket_path);

        ASSERT_NE(listener, nullptr);

        std::unique_ptr<TcpListener> tcp_listener = TcpListener::open("127.0.0.1", 0);

        ASSERT_NE(tcp_listener, nullptr);
        this->tcp_port = tcp_listener->port();

        this->manager.emplace(this->dispatcher, *this->events);
        this->manager->add_listener(std::move(listener));
        this->manager->add_listener(std::move(tcp_listener));
        this->thread = std::thread([this] { this->run_result = this->manager->run(); });
    }

    void TearDown() override
    {
        this->stop();
        this->manager.reset();
        this->events.reset();

        LocalSocketTest::TearDown();
    }

    bool stop()
    {
        if (this->thread.joinable())
        {
            this->events->post(ApplicationEvents::Event::Stop);
            this->thread.join();
        }

        return this->run_result;
    }

    int connect()
    {
        return with_timeout(this->connect_client());
    }

    int connect_remote()
    {
        return with_timeout(this->connect_tcp(this->tcp_port));
    }

    static int with_timeout(int fd)
    {
        const timeval timeout {wait_timeout_ms / 1000, 0};

        EXPECT_EQ(::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)), 0);

        return fd;
    }

    static std::optional<Response> receive(int fd)
    {
        FrameDecoder decoder;
        char         buf[4096];

        while (true)
        {
            Frame frame;

            switch (decoder.next(frame))
            {
            case FrameDecoder::Status::Ready:
                return decode_response(frame);

            case FrameDecoder::Status::TooLarge:
                return std::nullopt;

            case FrameDecoder::Status::Incomplete:
                break;
            }

            const ssize_t n = ::recv(fd, buf, sizeof(buf), 0);

            if (n <= 0)
            {
                return std::nullopt;
            }

            decoder.feed(buf, static_cast<std::size_t>(n));
        }
    }

    static std::optional<Response> request(int fd, const Command &command)
    {
        send_raw(fd, frame_bytes(encode_request(command)));

        return receive(fd);
    }

    std::optional<ApplicationEvents> events;
    std::optional<SessionManager>    manager;
    std::thread                      thread;
    bool                             run_result = false;
    std::uint16_t                    tcp_port   = 0;
};

TEST_F(SessionManagerTest, ServesClient)
{
    const int client = this->connect();

    expect_ok(request(client, ls));
}

TEST_F(SessionManagerTest, ServesTwoClientsAtOnce)
{
    const int first  = this->connect();
    const int second = this->connect();

    expect_ok(request(first, ls));
    expect_ok(request(second, ls));
    expect_ok(request(first, ls));
}

TEST_F(SessionManagerTest, ServesLocalAndRemoteClientsAtOnce)
{
    const int local  = this->connect();
    const int remote = this->connect_remote();

    expect_ok(request(remote, ls));
    expect_ok(request(local, ls));
    expect_ok(request(remote, ls));
}

TEST_F(SessionManagerTest, PartialFrameDoesNotBlockOtherClient)
{
    const int               first  = this->connect();
    const int               second = this->connect();
    const std::vector<char> bytes  = frame_bytes(encode_request(ls));
    const std::size_t       half   = bytes.size() / 2;

    send_raw(first, {bytes.begin(), bytes.begin() + half});

    expect_ok(request(second, ls));

    send_raw(first, {bytes.begin() + half, bytes.end()});

    expect_ok(receive(first));
}

TEST_F(SessionManagerTest, ServesClientsAfterOneDisconnects)
{
    const int first  = this->connect();
    const int second = this->connect();

    expect_ok(request(first, ls));
    expect_ok(request(second, ls));

    this->close_client(first);

    const int third = this->connect();

    expect_ok(request(third, ls));
    expect_ok(request(second, ls));
}

TEST_F(SessionManagerTest, StopEventEndsRun)
{
    EXPECT_TRUE(this->stop());
}
