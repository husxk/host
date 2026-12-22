#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include <poll.h>

#include "session/local_session_common.h"
#include "session/tcp_listener.h"

namespace
{

const char *const loopback = "127.0.0.1";

} // namespace

class TcpListenerTest : public LocalSocketTest
{
protected:
    void SetUp() override
    {
        LocalSocketTest::SetUp();

        this->listener = TcpListener::open(loopback, 0);

        ASSERT_NE(this->listener, nullptr);
    }

    std::unique_ptr<Session> accept_session()
    {
        if (!wait_ready(this->listener->fd(), POLLIN))
        {
            return nullptr;
        }

        return this->listener->accept(this->dispatcher);
    }

    std::unique_ptr<TcpListener> listener;
};

TEST_F(TcpListenerTest, OpenBindsPort)
{
    EXPECT_GE(this->listener->fd(), 0);
    EXPECT_NE(this->listener->port(), 0);
}

TEST_F(TcpListenerTest, OpenFailsOnInvalidAddress)
{
    EXPECT_EQ(TcpListener::open("not-an-ip", 0), nullptr);
    EXPECT_EQ(TcpListener::open("::1", 0), nullptr);
}

TEST_F(TcpListenerTest, OpenFailsWhenPortInUse)
{
    EXPECT_EQ(TcpListener::open(loopback, this->listener->port()), nullptr);
}

TEST_F(TcpListenerTest, AcceptWithoutClientReturnsNothing)
{
    EXPECT_EQ(this->listener->accept(this->dispatcher), nullptr);
}

TEST_F(TcpListenerTest, AcceptReturnsConnectedSession)
{
    this->connect_tcp(this->listener->port());

    const std::unique_ptr<Session> session = this->accept_session();

    ASSERT_NE(session, nullptr);
    EXPECT_TRUE(session->connected());
    EXPECT_GE(session->fd(), 0);
}

TEST_F(TcpListenerTest, SessionRespondsToRequest)
{
    const int client = this->connect_tcp(this->listener->port());

    const std::unique_ptr<Session> session = this->accept_session();

    ASSERT_NE(session, nullptr);

    send_raw(client, request_bytes(LsCommand {""}));

    const std::vector<Response> responses = pump_responses(*session, client, 1);

    ASSERT_EQ(responses.size(), 1U);
    EXPECT_EQ(responses[0].status, Response::Status::Ok);
    EXPECT_EQ(responses[0].cmd, LsCommand::name);
}
