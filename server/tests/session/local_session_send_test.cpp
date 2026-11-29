#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include <poll.h>
#include <sys/socket.h>

#include "session/local_session_common.h"

namespace
{

const Frame small_frame {R"({"cmd":"du","status":"ok","size":3})", {}};

Frame big_frame()
{
    Frame frame {R"({"cmd":"show","status":"ok"})", std::vector<char>(max_payload_size)};

    for (std::size_t i = 0; i < frame.payload.size(); ++i)
    {
        frame.payload[i] = static_cast<char>(i % 251);
    }

    return frame;
}

void expect_frame(const std::optional<Frame> &actual, const Frame &expected)
{
    ASSERT_TRUE(actual.has_value());
    EXPECT_EQ(actual->json, expected.json);
    EXPECT_EQ(actual->payload, expected.payload);
}

} // namespace

class LocalSessionSendTest : public OpenSessionTest
{
protected:
    // Reads frames on the client side, giving the session a chance to flush whenever it can write.
    std::vector<Frame> receive(int client, std::size_t count)
    {
        FrameDecoder       decoder;
        std::vector<Frame> frames;
        char               buf[4096];

        while (frames.size() < count)
        {
            Frame frame;

            if (decoder.next(frame) == FrameDecoder::Status::Ready)
            {
                frames.push_back(std::move(frame));
                continue;
            }

            pollfd writable {this->session->fd(), POLLOUT, 0};

            if (this->session->has_pending_output() && ::poll(&writable, 1, 0) > 0)
            {
                this->session->on_writable();
            }

            const ssize_t n = ::recv(client, buf, sizeof(buf), MSG_DONTWAIT);

            if (n > 0)
            {
                decoder.feed(buf, static_cast<std::size_t>(n));
            }
            else if (n == 0 || !this->session->has_pending_output())
            {
                pollfd pfd {client, POLLIN, 0};

                if (::poll(&pfd, 1, wait_timeout_ms) <= 0)
                {
                    ADD_FAILURE() << "timed out waiting for frame " << frames.size();
                    break;
                }
            }
        }

        return frames;
    }
};

TEST_F(LocalSessionSendTest, SendWithoutClientFails)
{
    EXPECT_FALSE(this->session->send(small_frame));
    EXPECT_FALSE(this->session->has_pending_output());
}

TEST_F(LocalSessionSendTest, SendDeliversFrame)
{
    const int client = this->accept_client(*this->session);

    EXPECT_TRUE(this->session->send(small_frame));
    EXPECT_FALSE(this->session->has_pending_output());
    EXPECT_EQ(this->session->events(), POLLIN);

    const std::vector<Frame> frames = this->receive(client, 1);

    ASSERT_EQ(frames.size(), 1u);
    expect_frame(frames[0], small_frame);
}

TEST_F(LocalSessionSendTest, SendBuffersWhenSocketIsFull)
{
    const int   client = this->accept_client(*this->session);
    const Frame big    = big_frame();

    EXPECT_TRUE(this->session->send(big));
    EXPECT_TRUE(this->session->has_pending_output());
    EXPECT_EQ(this->session->events(), POLLOUT);

    const std::vector<Frame> frames = this->receive(client, 1);

    ASSERT_EQ(frames.size(), 1u);
    expect_frame(frames[0], big);
    EXPECT_FALSE(this->session->has_pending_output());
    EXPECT_EQ(this->session->events(), POLLIN);
}

TEST_F(LocalSessionSendTest, SendQueuesBehindPendingOutput)
{
    const int   client = this->accept_client(*this->session);
    const Frame big    = big_frame();

    EXPECT_TRUE(this->session->send(big));
    ASSERT_TRUE(this->session->has_pending_output());
    EXPECT_TRUE(this->session->send(small_frame));

    const std::vector<Frame> frames = this->receive(client, 2);

    ASSERT_EQ(frames.size(), 2u);
    expect_frame(frames[0], big);
    expect_frame(frames[1], small_frame);
}

TEST_F(LocalSessionSendTest, SendTooLargeFrameFails)
{
    this->accept_client(*this->session);

    const Frame too_large {"{}", std::vector<char>(max_payload_size + 1)};

    EXPECT_FALSE(this->session->send(too_large));
    EXPECT_TRUE(this->session->connected());
    EXPECT_FALSE(this->session->has_pending_output());
}

TEST_F(LocalSessionSendTest, SendToClosedClientDisconnects)
{
    const int client = this->accept_client(*this->session);

    this->close_client(client);

    EXPECT_FALSE(this->session->send(small_frame));
    EXPECT_FALSE(this->session->connected());
}

TEST_F(LocalSessionSendTest, OnWritableToClosedClientDisconnects)
{
    const int client = this->accept_client(*this->session);

    EXPECT_TRUE(this->session->send(big_frame()));
    ASSERT_TRUE(this->session->has_pending_output());

    this->close_client(client);

    ASSERT_TRUE(wait_ready(*this->session));
    this->session->on_writable();

    EXPECT_FALSE(this->session->connected());
    EXPECT_FALSE(this->session->has_pending_output());
}

TEST_F(LocalSessionSendTest, DisconnectClearsPendingOutput)
{
    this->accept_client(*this->session);

    EXPECT_TRUE(this->session->send(big_frame()));
    ASSERT_TRUE(this->session->has_pending_output());

    this->session->disconnect();

    EXPECT_FALSE(this->session->has_pending_output());
    EXPECT_EQ(this->session->events(), POLLIN);
}
