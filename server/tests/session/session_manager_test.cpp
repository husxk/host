#include <filesystem>
#include <memory>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <sys/socket.h>
#include <sys/time.h>

#include "application_events.h"
#include "command/command_dispatcher.h"
#include "message.h"
#include "session/local_session_common.h"
#include "session/session_manager.h"
#include "storage/file_tree.h"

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

        std::filesystem::create_directories(this->root_path);

        std::optional<ApplicationEvents> opened_events = ApplicationEvents::open();

        ASSERT_TRUE(opened_events.has_value());
        this->events.emplace(std::move(*opened_events));

        std::optional<LocalListener> listener = LocalListener::open(this->socket_path);

        ASSERT_TRUE(listener.has_value());

        auto tree       = std::make_shared<FileTree>(this->root_path);
        auto dispatcher = std::make_shared<CommandDispatcher>(tree);

        this->manager.emplace(std::move(*listener), dispatcher, *this->events);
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
        const int     fd = this->connect_client();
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

    std::filesystem::path            root_path = this->path("root");
    std::optional<ApplicationEvents> events;
    std::optional<SessionManager>    manager;
    std::thread                      thread;
    bool                             run_result = false;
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

TEST_F(SessionManagerTest, FreedSlotIsReused)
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
