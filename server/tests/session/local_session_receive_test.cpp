#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include <poll.h>

#include "session/local_session_common.h"

namespace
{

const LsCommand    ls {""};
const WriteCommand write_hi {"f", {'h', 'i'}};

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

TEST_F(LocalSessionReceiveTest, HandleAfterDisconnectDoesNothing)
{
    send_raw(this->client, request_bytes(ls));
    this->session->disconnect();
    this->session->handle(POLLIN);

    EXPECT_FALSE(this->session->connected());
    EXPECT_FALSE(has_data(this->client));
}

TEST_F(LocalSessionReceiveTest, HandleWithoutDataKeepsConnection)
{
    this->session->handle(POLLIN);

    EXPECT_TRUE(this->session->connected());
    EXPECT_FALSE(has_data(this->client));
}

TEST_F(LocalSessionReceiveTest, RespondsToRequest)
{
    send_raw(this->client, request_bytes(write_hi));

    const std::vector<Response> responses = pump_responses(*this->session, this->client, 1);

    ASSERT_EQ(responses.size(), 1u);
    EXPECT_EQ(responses[0].status, Response::Status::Ok);
    EXPECT_EQ(responses[0].cmd, WriteCommand::name);
    EXPECT_EQ(this->read_file("root/f"), "hi");
}

TEST_F(LocalSessionReceiveTest, RequestSplitAcrossReads)
{
    const std::vector<char> bytes = request_bytes(write_hi);
    const std::size_t       half  = bytes.size() / 2;

    send_raw(this->client, {bytes.begin(), bytes.begin() + half});
    pump(*this->session);

    EXPECT_FALSE(has_data(this->client));

    send_raw(this->client, {bytes.begin() + half, bytes.end()});

    const std::vector<Response> responses = pump_responses(*this->session, this->client, 1);

    ASSERT_EQ(responses.size(), 1u);
    EXPECT_EQ(responses[0].status, Response::Status::Ok);
    EXPECT_EQ(this->read_file("root/f"), "hi");
}

TEST_F(LocalSessionReceiveTest, TwoRequestsInOneRead)
{
    std::vector<char>       bytes  = request_bytes(write_hi);
    const std::vector<char> second = request_bytes(ls);

    bytes.insert(bytes.end(), second.begin(), second.end());

    send_raw(this->client, bytes);

    const std::vector<Response> responses = pump_responses(*this->session, this->client, 2);

    ASSERT_EQ(responses.size(), 2u);
    EXPECT_EQ(responses[0].cmd, WriteCommand::name);
    EXPECT_EQ(responses[1].cmd, LsCommand::name);
    EXPECT_EQ(std::get<LsReply>(responses[1].body).entries, std::vector<std::string> {"f"});
}

TEST_F(LocalSessionReceiveTest, InvalidRequestKeepsConnection)
{
    send_raw(this->client, frame_bytes(Frame {"{}", {}}));

    const std::vector<Response> responses = pump_responses(*this->session, this->client, 1);

    ASSERT_EQ(responses.size(), 1u);
    EXPECT_EQ(responses[0].status, Response::Status::Invalid);
    EXPECT_TRUE(this->session->connected());
}

TEST_F(LocalSessionReceiveTest, TooLargeFrameDisconnects)
{
    send_raw(this->client, prefix(max_json_size + 1, 0));
    pump(*this->session);

    EXPECT_FALSE(this->session->connected());
    EXPECT_LT(this->session->fd(), 0);
}

TEST_F(LocalSessionReceiveTest, ClientHangupDisconnects)
{
    this->close_client(this->client);
    pump(*this->session);

    EXPECT_FALSE(this->session->connected());
}
