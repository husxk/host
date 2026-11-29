#include <cstdint>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include <poll.h>

#include "session/local_session_common.h"

namespace
{

const Frame first_frame {R"({"cmd":"ls","path":""})", {}};
const Frame second_frame {R"({"cmd":"write","path":"f"})", {'h', 'i'}};

void expect_frame(const std::optional<Frame> &actual, const Frame &expected)
{
    ASSERT_TRUE(actual.has_value());
    EXPECT_EQ(actual->json, expected.json);
    EXPECT_EQ(actual->payload, expected.payload);
}

std::vector<char> prefix(std::uint32_t json_size, std::uint32_t payload_size)
{
    std::vector<char> bytes;

    for (const std::uint32_t value : {json_size, payload_size})
    {
        for (int shift = 0; shift < 32; shift += 8)
        {
            bytes.push_back(static_cast<char>((value >> shift) & 0xff));
        }
    }

    return bytes;
}

} // namespace

class LocalSessionReceiveTest : public OpenSessionTest
{
};

TEST_F(LocalSessionReceiveTest, OnReadableAcceptsClient)
{
    const int listen_fd = this->session->fd();

    this->accept_client(*this->session);

    EXPECT_TRUE(this->session->connected());
    EXPECT_NE(this->session->fd(), listen_fd);
    EXPECT_EQ(this->session->events(), POLLIN);
}

TEST_F(LocalSessionReceiveTest, NextFrameWithoutClientReturnsNothing)
{
    EXPECT_FALSE(this->session->next_frame().has_value());
}

TEST_F(LocalSessionReceiveTest, NextFrameWithoutDataReturnsNothing)
{
    this->accept_client(*this->session);

    EXPECT_FALSE(this->session->next_frame().has_value());
}

TEST_F(LocalSessionReceiveTest, ReceivesFrame)
{
    const int client = this->accept_client(*this->session);

    send_raw(client, frame_bytes(second_frame));
    pump(*this->session);

    expect_frame(this->session->next_frame(), second_frame);
    EXPECT_FALSE(this->session->next_frame().has_value());
}

TEST_F(LocalSessionReceiveTest, ReceivesFrameSplitAcrossReads)
{
    const int               client = this->accept_client(*this->session);
    const std::vector<char> bytes  = frame_bytes(second_frame);
    const std::size_t       half   = bytes.size() / 2;

    send_raw(client, {bytes.begin(), bytes.begin() + half});
    pump(*this->session);

    EXPECT_FALSE(this->session->next_frame().has_value());

    send_raw(client, {bytes.begin() + half, bytes.end()});
    pump(*this->session);

    expect_frame(this->session->next_frame(), second_frame);
}

TEST_F(LocalSessionReceiveTest, ReceivesTwoFramesInOneRead)
{
    const int         client = this->accept_client(*this->session);
    std::vector<char> bytes  = frame_bytes(first_frame);
    std::vector<char> second = frame_bytes(second_frame);

    bytes.insert(bytes.end(), second.begin(), second.end());

    send_raw(client, bytes);
    pump(*this->session);

    expect_frame(this->session->next_frame(), first_frame);
    expect_frame(this->session->next_frame(), second_frame);
    EXPECT_FALSE(this->session->next_frame().has_value());
}

TEST_F(LocalSessionReceiveTest, TooLargeFrameDisconnects)
{
    const int listen_fd = this->session->fd();
    const int client    = this->accept_client(*this->session);

    send_raw(client, prefix(max_json_size + 1, 0));
    pump(*this->session);

    EXPECT_FALSE(this->session->next_frame().has_value());
    EXPECT_FALSE(this->session->connected());
    EXPECT_EQ(this->session->fd(), listen_fd);
}

TEST_F(LocalSessionReceiveTest, ClientHangupDisconnects)
{
    const int client = this->accept_client(*this->session);

    this->close_client(client);
    pump(*this->session);

    EXPECT_FALSE(this->session->connected());
}

TEST_F(LocalSessionReceiveTest, DisconnectResetsDecoder)
{
    const int               first = this->accept_client(*this->session);
    const std::vector<char> bytes = frame_bytes(first_frame);

    send_raw(first, {bytes.begin(), bytes.begin() + bytes.size() / 2});
    pump(*this->session);
    this->session->disconnect();

    const int second = this->accept_client(*this->session);

    send_raw(second, frame_bytes(second_frame));
    pump(*this->session);

    expect_frame(this->session->next_frame(), second_frame);
}
