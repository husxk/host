#include <cstddef>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <poll.h>

#include "session/local_session_common.h"

namespace
{

// Enough show responses to fill the socket buffer, so output stays pending.
constexpr std::size_t flood_count = 200;

const LsCommand   ls {""};
const ShowCommand show {"f"};

std::string file_content()
{
    std::string content(FileTree::block_size, '\0');

    for (std::size_t i = 0; i < content.size(); ++i)
    {
        content[i] = static_cast<char>(i % 251);
    }

    return content;
}

} // namespace

class LocalSessionSendTest : public LocalSessionTest
{
protected:
    void SetUp() override
    {
        LocalSessionTest::SetUp();

        this->make_file("root/f", file_content());
    }

    void flood()
    {
        std::vector<char>       bytes;
        const std::vector<char> request = request_bytes(show);

        for (std::size_t i = 0; i < flood_count; ++i)
        {
            bytes.insert(bytes.end(), request.begin(), request.end());
        }

        send_raw(this->client, bytes);
        pump(*this->session);
    }
};

TEST_F(LocalSessionSendTest, ResponseDeliversPayload)
{
    send_raw(this->client, request_bytes(show));

    const std::vector<Response> responses = pump_responses(*this->session, this->client, 1);
    const std::string           content   = file_content();

    ASSERT_EQ(responses.size(), 1u);
    EXPECT_EQ(responses[0].status, Response::Status::Ok);
    EXPECT_EQ(std::string(responses[0].payload.begin(), responses[0].payload.end()), content);
    EXPECT_EQ(this->session->events(), POLLIN);
}

TEST_F(LocalSessionSendTest, OutputBuffersWhenSocketIsFull)
{
    this->flood();

    EXPECT_EQ(this->session->events(), POLLOUT);

    const std::vector<Response> responses = pump_responses(*this->session, this->client, flood_count);

    ASSERT_EQ(responses.size(), flood_count);
    EXPECT_EQ(this->session->events(), POLLIN);
}

TEST_F(LocalSessionSendTest, RequestsWaitBehindPendingOutput)
{
    this->flood();

    ASSERT_EQ(this->session->events(), POLLOUT);

    send_raw(this->client, request_bytes(ls));

    const std::vector<Response> responses = pump_responses(*this->session, this->client, flood_count + 1);

    ASSERT_EQ(responses.size(), flood_count + 1);

    for (std::size_t i = 0; i < flood_count; ++i)
    {
        EXPECT_EQ(responses[i].cmd, ShowCommand::name);
    }

    EXPECT_EQ(responses.back().cmd, LsCommand::name);
}

TEST_F(LocalSessionSendTest, ResponseToClosedClientDisconnects)
{
    send_raw(this->client, request_bytes(ls));
    this->close_client(this->client);

    pump(*this->session);

    EXPECT_FALSE(this->session->connected());
}

TEST_F(LocalSessionSendTest, WritableToClosedClientDisconnects)
{
    this->flood();

    ASSERT_EQ(this->session->events(), POLLOUT);

    this->close_client(this->client);

    ASSERT_TRUE(wait_ready(this->session->fd(), POLLOUT));
    this->session->handle(POLLOUT);

    EXPECT_FALSE(this->session->connected());
    EXPECT_EQ(this->session->events(), POLLIN);
}

TEST_F(LocalSessionSendTest, DisconnectClearsPendingOutput)
{
    this->flood();

    ASSERT_EQ(this->session->events(), POLLOUT);

    this->session->disconnect();

    EXPECT_EQ(this->session->events(), POLLIN);
}
