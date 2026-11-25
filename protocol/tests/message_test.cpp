#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "message.h"

using Bytes  = std::vector<char>;
using Status = Response::Status;

namespace
{

template <typename T>
T round_trip(const T &command)
{
    const std::optional<Command> decoded = decode_request(encode_request(command));

    if (!decoded || !std::holds_alternative<T>(*decoded))
    {
        ADD_FAILURE() << "round trip failed for " << T::name;
        return T {};
    }

    return std::get<T>(*decoded);
}

bool decodes(const std::string &json, const Bytes &payload = {})
{
    return decode_request(Frame {json, payload}).has_value();
}

std::optional<Response> round_trip(const Command &request, const Response &response)
{
    return decode_response(request, encode_response(response));
}

bool decodes_response(const Command &request, const std::string &json)
{
    return decode_response(request, Frame {json, {}}).has_value();
}

} // namespace

TEST(MessageRequestTest, LsRoundTrip)
{
    EXPECT_EQ(round_trip(LsCommand {"a/b"}).path, "a/b");
}

TEST(MessageRequestTest, ShowRoundTrip)
{
    constexpr std::uint64_t max_offset = std::numeric_limits<std::uint64_t>::max();

    const ShowCommand command = round_trip(ShowCommand {"f", max_offset});

    EXPECT_EQ(command.path, "f");
    EXPECT_EQ(command.offset, max_offset);
}

TEST(MessageRequestTest, WriteRoundTrip)
{
    const Frame        frame   = encode_request(WriteCommand {"f", {'a', '\0', 'b'}});
    const WriteCommand command = round_trip(WriteCommand {"f", {'a', '\0', 'b'}});

    EXPECT_EQ(frame.payload, (Bytes {'a', '\0', 'b'}));
    EXPECT_EQ(command.path, "f");
    EXPECT_EQ(command.data, (Bytes {'a', '\0', 'b'}));
}

TEST(MessageRequestTest, PathRoundTrip)
{
    EXPECT_EQ(round_trip(StatCommand {"s"}).path, "s");
    EXPECT_EQ(round_trip(MkdirCommand {"m"}).path, "m");
    EXPECT_EQ(round_trip(RmCommand {"r"}).path, "r");
    EXPECT_EQ(round_trip(DuCommand {"d"}).path, "d");
}

TEST(MessageRequestTest, MvRoundTrip)
{
    const MvCommand command = round_trip(MvCommand {"a", "b"});

    EXPECT_EQ(command.src, "a");
    EXPECT_EQ(command.dst, "b");
}

TEST(MessageRequestTest, DfRoundTrip)
{
    const std::optional<Command> command = decode_request(encode_request(DfCommand {}));

    ASSERT_TRUE(command.has_value());
    EXPECT_TRUE(std::holds_alternative<DfCommand>(*command));
}

TEST(MessageRequestTest, PathWithSpecialCharacters)
{
    EXPECT_EQ(round_trip(LsCommand {"a \"q\"\\ \xc5\xbc"}).path, "a \"q\"\\ \xc5\xbc");
}

TEST(MessageRequestTest, ShowWithoutOffsetStartsAtZero)
{
    const std::optional<Command> command = decode_request(Frame {R"({"cmd":"show","path":"f"})", {}});

    ASSERT_TRUE(command.has_value());
    EXPECT_EQ(std::get<ShowCommand>(*command).offset, 0u);
}

TEST(MessageRequestTest, InvalidJsonFails)
{
    EXPECT_FALSE(decodes("not json"));
    EXPECT_FALSE(decodes(""));
}

TEST(MessageRequestTest, NonObjectFails)
{
    EXPECT_FALSE(decodes(R"(["ls"])"));
}

TEST(MessageRequestTest, MissingCmdFails)
{
    EXPECT_FALSE(decodes(R"({"path":"a"})"));
}

TEST(MessageRequestTest, NonStringCmdFails)
{
    EXPECT_FALSE(decodes(R"({"cmd":1,"path":"a"})"));
}

TEST(MessageRequestTest, UnknownCmdFails)
{
    EXPECT_FALSE(decodes(R"({"cmd":"no_such_command","path":"a"})"));
}

TEST(MessageRequestTest, MissingArgumentFails)
{
    EXPECT_FALSE(decodes(R"({"cmd":"ls"})"));
    EXPECT_FALSE(decodes(R"({"cmd":"mv","src":"a"})"));
    EXPECT_FALSE(decodes(R"({"cmd":"mv","dst":"b"})"));
    EXPECT_FALSE(decodes(R"({"cmd":"write"})", {'a'}));
}

TEST(MessageRequestTest, WrongArgumentTypeFails)
{
    EXPECT_FALSE(decodes(R"({"cmd":"ls","path":1})"));
    EXPECT_FALSE(decodes(R"({"cmd":"show","path":"f","offset":"1"})"));
    EXPECT_FALSE(decodes(R"({"cmd":"show","path":"f","offset":-1})"));
}

TEST(MessageResponseTest, OkWithoutResultsRoundTrip)
{
    const std::optional<Response> response = round_trip(RmCommand {"f"}, Response {Status::Ok});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->status, Status::Ok);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(response->body));
    EXPECT_TRUE(response->payload.empty());
}

TEST(MessageResponseTest, FailedRoundTrip)
{
    const std::optional<Response> response = round_trip(StatCommand {"f"}, Response {Status::Failed});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->status, Status::Failed);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(response->body));
}

TEST(MessageResponseTest, LsRoundTrip)
{
    const std::optional<Response> response = round_trip(LsCommand {"a"}, Response {Status::Ok, Response::Names {"d/", "f"}});

    ASSERT_TRUE(response.has_value());
    ASSERT_TRUE(std::holds_alternative<Response::Names>(response->body));
    EXPECT_EQ(std::get<Response::Names>(response->body), (Response::Names {"d/", "f"}));
}

TEST(MessageResponseTest, LsEmptyRoundTrip)
{
    const std::optional<Response> response = round_trip(LsCommand {"a"}, Response {Status::Ok, Response::Names {}});

    ASSERT_TRUE(response.has_value());
    ASSERT_TRUE(std::holds_alternative<Response::Names>(response->body));
    EXPECT_TRUE(std::get<Response::Names>(response->body).empty());
}

TEST(MessageResponseTest, ShowRoundTrip)
{
    const std::optional<Response> response = round_trip(ShowCommand {"f"}, Response {Status::MoreData, {}, {'a', '\0', 'b'}});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->status, Status::MoreData);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(response->body));
    EXPECT_EQ(response->payload, (Bytes {'a', '\0', 'b'}));
}

TEST(MessageResponseTest, StatRoundTrip)
{
    for (const EntryType type : {EntryType::File, EntryType::Directory})
    {
        const std::optional<Response> response = round_trip(StatCommand {"f"}, Response {Status::Ok, StatReply {type, 3, 1700000000}});

        ASSERT_TRUE(response.has_value());
        ASSERT_TRUE(std::holds_alternative<StatReply>(response->body));

        const StatReply &stat = std::get<StatReply>(response->body);

        EXPECT_EQ(stat.type, type);
        EXPECT_EQ(stat.size, 3u);
        EXPECT_EQ(stat.mtime, 1700000000u);
    }
}

TEST(MessageResponseTest, DfRoundTrip)
{
    const std::optional<Response> response = round_trip(DfCommand {}, Response {Status::Ok, DfReply {1, 2, 3}});

    ASSERT_TRUE(response.has_value());
    ASSERT_TRUE(std::holds_alternative<DfReply>(response->body));

    const DfReply &df = std::get<DfReply>(response->body);

    EXPECT_EQ(df.capacity, 1u);
    EXPECT_EQ(df.free, 2u);
    EXPECT_EQ(df.available, 3u);
}

TEST(MessageResponseTest, DuRoundTrip)
{
    const std::optional<Response> response = round_trip(DuCommand {"a"}, Response {Status::Ok, DuReply {42}});

    ASSERT_TRUE(response.has_value());
    ASSERT_TRUE(std::holds_alternative<DuReply>(response->body));
    EXPECT_EQ(std::get<DuReply>(response->body).size, 42u);
}

TEST(MessageResponseTest, InvalidJsonFails)
{
    EXPECT_FALSE(decodes_response(RmCommand {"f"}, "not json"));
}

TEST(MessageResponseTest, MissingStatusFails)
{
    EXPECT_FALSE(decodes_response(RmCommand {"f"}, R"({})"));
}

TEST(MessageResponseTest, UnknownStatusFails)
{
    EXPECT_FALSE(decodes_response(RmCommand {"f"}, R"({"status":"no_such_status"})"));
}

TEST(MessageResponseTest, MissingResultFails)
{
    EXPECT_FALSE(decodes_response(LsCommand {"a"}, R"({"status":"ok"})"));
    EXPECT_FALSE(decodes_response(StatCommand {"f"}, R"({"status":"ok","type":"file","size":1})"));
    EXPECT_FALSE(decodes_response(DfCommand {}, R"({"status":"ok","capacity":1,"free":2})"));
    EXPECT_FALSE(decodes_response(DuCommand {"a"}, R"({"status":"ok"})"));
}

TEST(MessageResponseTest, UnknownTypeFails)
{
    EXPECT_FALSE(decodes_response(StatCommand {"f"}, R"({"status":"ok","type":"no_such_type","size":1,"mtime":1})"));
}

TEST(MessageResponseTest, NonStringEntryFails)
{
    EXPECT_FALSE(decodes_response(LsCommand {"a"}, R"({"status":"ok","entries":["a",1]})"));
}

TEST(MessageResponseTest, FailedIgnoresResults)
{
    EXPECT_TRUE(decodes_response(DuCommand {"a"}, R"({"status":"failed"})"));
}
