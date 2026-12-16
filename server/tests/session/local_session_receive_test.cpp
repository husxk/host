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

class LocalSessionReceiveTest : public LocalSessionTest
{
};

TEST_F(LocalSessionReceiveTest, NextFrameAfterDisconnectReturnsNothing)
{
    send_raw(this->client, frame_bytes(second_frame));
    pump(*this->session);
    this->session->disconnect();

    EXPECT_FALSE(this->session->next_frame().has_value());
}

TEST_F(LocalSessionReceiveTest, NextFrameWithoutDataReturnsNothing)
{
    EXPECT_FALSE(this->session->next_frame().has_value());
}

TEST_F(LocalSessionReceiveTest, ReceivesFrame)
{
    send_raw(this->client, frame_bytes(second_frame));
    pump(*this->session);

    expect_frame(this->session->next_frame(), second_frame);
    EXPECT_FALSE(this->session->next_frame().has_value());
}

TEST_F(LocalSessionReceiveTest, ReceivesFrameSplitAcrossReads)
{
    const std::vector<char> bytes = frame_bytes(second_frame);
    const std::size_t       half  = bytes.size() / 2;

    send_raw(this->client, {bytes.begin(), bytes.begin() + half});
    pump(*this->session);

    EXPECT_FALSE(this->session->next_frame().has_value());

    send_raw(this->client, {bytes.begin() + half, bytes.end()});
    pump(*this->session);

    expect_frame(this->session->next_frame(), second_frame);
}

TEST_F(LocalSessionReceiveTest, ReceivesTwoFramesInOneRead)
{
    std::vector<char> bytes  = frame_bytes(first_frame);
    std::vector<char> second = frame_bytes(second_frame);

    bytes.insert(bytes.end(), second.begin(), second.end());

    send_raw(this->client, bytes);
    pump(*this->session);

    expect_frame(this->session->next_frame(), first_frame);
    expect_frame(this->session->next_frame(), second_frame);
    EXPECT_FALSE(this->session->next_frame().has_value());
}

TEST_F(LocalSessionReceiveTest, TooLargeFrameDisconnects)
{
    send_raw(this->client, prefix(max_json_size + 1, 0));
    pump(*this->session);

    EXPECT_FALSE(this->session->next_frame().has_value());
    EXPECT_FALSE(this->session->connected());
    EXPECT_LT(this->session->fd(), 0);
}

TEST_F(LocalSessionReceiveTest, ClientHangupDisconnects)
{
    this->close_client(this->client);
    pump(*this->session);

    EXPECT_FALSE(this->session->connected());
}
