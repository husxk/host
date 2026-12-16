#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <poll.h>
#include <sys/socket.h>

#include "session/local_session_common.h"

namespace
{

const Frame frame {R"({"cmd":"ls","path":""})", {}};

} // namespace

class LocalSessionMoveTest : public LocalSessionTest
{
};

TEST_F(LocalSessionMoveTest, MoveConstructTransfersConnection)
{
    const int               fd    = this->session->fd();
    const std::vector<char> bytes = frame_bytes(frame);
    const std::size_t       half  = bytes.size() / 2;

    send_raw(this->client, {bytes.begin(), bytes.begin() + half});
    pump(*this->session);

    LocalSession target(std::move(*this->session));

    EXPECT_TRUE(target.connected());
    EXPECT_EQ(target.fd(), fd);
    EXPECT_FALSE(this->session->connected());
    EXPECT_LT(this->session->fd(), 0);
    EXPECT_FALSE(this->session->has_pending_output());

    this->session.reset();

    send_raw(this->client, {bytes.begin() + half, bytes.end()});
    pump(target);

    const std::optional<Frame> received = target.next_frame();

    ASSERT_TRUE(received.has_value());
    EXPECT_EQ(received->json, frame.json);
}

TEST_F(LocalSessionMoveTest, MoveAssignClosesOwnConnection)
{
    const int                   second_client = this->connect_client();
    std::optional<LocalSession> second        = this->accept_session();

    ASSERT_TRUE(second.has_value());

    const int second_fd = second->fd();

    *this->session = std::move(*second);

    EXPECT_TRUE(this->session->connected());
    EXPECT_EQ(this->session->fd(), second_fd);
    EXPECT_FALSE(second->connected());
    EXPECT_LT(second->fd(), 0);

    second.reset();

    char buf;

    ASSERT_TRUE(wait_ready(this->client, POLLIN));
    EXPECT_EQ(::recv(this->client, &buf, sizeof(buf), MSG_DONTWAIT), 0);

    send_raw(second_client, frame_bytes(frame));
    pump(*this->session);

    const std::optional<Frame> received = this->session->next_frame();

    ASSERT_TRUE(received.has_value());
    EXPECT_EQ(received->json, frame.json);
}
