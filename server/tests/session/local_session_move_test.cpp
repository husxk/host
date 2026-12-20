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

const LsCommand ls {""};

void expect_ls_ok(const std::vector<Response> &responses)
{
    ASSERT_EQ(responses.size(), 1u);
    EXPECT_EQ(responses[0].status, Response::Status::Ok);
    EXPECT_EQ(responses[0].cmd, LsCommand::name);
}

} // namespace

class LocalSessionMoveTest : public LocalSessionTest
{
};

TEST_F(LocalSessionMoveTest, MoveConstructTransfersConnection)
{
    const int               fd    = this->session->fd();
    const std::vector<char> bytes = request_bytes(ls);
    const std::size_t       half  = bytes.size() / 2;

    send_raw(this->client, {bytes.begin(), bytes.begin() + half});
    pump(*this->session);

    LocalSession target(std::move(*this->session));

    EXPECT_TRUE(target.connected());
    EXPECT_EQ(target.fd(), fd);
    EXPECT_FALSE(this->session->connected());
    EXPECT_LT(this->session->fd(), 0);
    EXPECT_EQ(this->session->events(), POLLIN);

    this->session.reset();

    send_raw(this->client, {bytes.begin() + half, bytes.end()});

    expect_ls_ok(pump_responses(target, this->client, 1));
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

    send_raw(second_client, request_bytes(ls));

    expect_ls_ok(pump_responses(*this->session, second_client, 1));
}
