#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>
#include <rapidjson/document.h>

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

::testing::AssertionResult same_json(const std::string &actual, const std::string &expected)
{
    rapidjson::Document a;
    rapidjson::Document b;

    a.Parse(actual.c_str());
    b.Parse(expected.c_str());

    if (a.HasParseError() || b.HasParseError() || a != b)
    {
        return ::testing::AssertionFailure() << actual << " != " << expected;
    }

    return ::testing::AssertionSuccess();
}

bool decodes(const std::string &json, const Bytes &payload = {})
{
    return decode_request(Frame {json, payload}).has_value();
}

std::optional<Response> round_trip(const Response &response)
{
    return decode_response(encode_response(response));
}

bool decodes_response(const std::string &json)
{
    return decode_response(Frame {json, {}}).has_value();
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
    const std::optional<Response> response = round_trip(Response {Status::Ok, {}, {}, RmCommand::name});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->status, Status::Ok);
    EXPECT_EQ(response->cmd, RmCommand::name);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(response->body));
    EXPECT_TRUE(response->payload.empty());
}

TEST(MessageResponseTest, FailedRoundTrip)
{
    const std::optional<Response> response = round_trip(Response {Status::Failed, {}, {}, StatCommand::name});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->status, Status::Failed);
    EXPECT_EQ(response->cmd, StatCommand::name);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(response->body));
}

TEST(MessageResponseTest, InvalidRoundTrip)
{
    const Frame                   frame    = encode_response(Response {Status::Invalid});
    const std::optional<Response> response = decode_response(frame);

    EXPECT_TRUE(same_json(frame.json, R"({"status":"invalid"})"));
    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->status, Status::Invalid);
    EXPECT_TRUE(response->cmd.empty());
}

TEST(MessageResponseTest, LsRoundTrip)
{
    const std::optional<Response> response = round_trip(Response {Status::Ok, LsReply {{"d/", "f"}}, {}, LsCommand::name});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->cmd, LsCommand::name);
    ASSERT_TRUE(std::holds_alternative<LsReply>(response->body));
    EXPECT_EQ(std::get<LsReply>(response->body).entries, (std::vector<std::string> {"d/", "f"}));
}

TEST(MessageResponseTest, LsEmptyRoundTrip)
{
    const std::optional<Response> response = round_trip(Response {Status::Ok, LsReply {}, {}, LsCommand::name});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->cmd, LsCommand::name);
    ASSERT_TRUE(std::holds_alternative<LsReply>(response->body));
    EXPECT_TRUE(std::get<LsReply>(response->body).entries.empty());
}

TEST(MessageResponseTest, ShowRoundTrip)
{
    const std::optional<Response> response = round_trip(Response {Status::MoreData, {}, {'a', '\0', 'b'}, ShowCommand::name});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->cmd, ShowCommand::name);
    EXPECT_EQ(response->status, Status::MoreData);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(response->body));
    EXPECT_EQ(response->payload, (Bytes {'a', '\0', 'b'}));
}

TEST(MessageResponseTest, StatRoundTrip)
{
    for (const EntryType type : {EntryType::File, EntryType::Directory})
    {
        const std::optional<Response> response = round_trip(Response {Status::Ok, StatReply {type, 3, 1700000000}, {}, StatCommand::name});

        ASSERT_TRUE(response.has_value());
        EXPECT_EQ(response->cmd, StatCommand::name);
        ASSERT_TRUE(std::holds_alternative<StatReply>(response->body));

        const StatReply &stat = std::get<StatReply>(response->body);

        EXPECT_EQ(stat.file_type, type);
        EXPECT_EQ(stat.size, 3u);
        EXPECT_EQ(stat.mtime, 1700000000u);
    }
}

TEST(MessageResponseTest, DfRoundTrip)
{
    const std::optional<Response> response = round_trip(Response {Status::Ok, DfReply {1, 2, 3}, {}, DfCommand::name});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->cmd, DfCommand::name);
    ASSERT_TRUE(std::holds_alternative<DfReply>(response->body));

    const DfReply &df = std::get<DfReply>(response->body);

    EXPECT_EQ(df.capacity, 1u);
    EXPECT_EQ(df.free, 2u);
    EXPECT_EQ(df.available, 3u);
}

TEST(MessageResponseTest, DuRoundTrip)
{
    const std::optional<Response> response = round_trip(Response {Status::Ok, DuReply {42}, {}, DuCommand::name});

    ASSERT_TRUE(response.has_value());
    EXPECT_EQ(response->cmd, DuCommand::name);
    ASSERT_TRUE(std::holds_alternative<DuReply>(response->body));
    EXPECT_EQ(std::get<DuReply>(response->body).size, 42u);
}

TEST(MessageResponseTest, InvalidJsonFails)
{
    EXPECT_FALSE(decodes_response("not json"));
}

TEST(MessageResponseTest, MissingStatusFails)
{
    EXPECT_FALSE(decodes_response(R"({"cmd":"rm"})"));
}

TEST(MessageResponseTest, UnknownStatusFails)
{
    EXPECT_FALSE(decodes_response(R"({"cmd":"rm","status":"no_such_status"})"));
}

TEST(MessageResponseTest, MissingCmdFails)
{
    EXPECT_FALSE(decodes_response(R"({"status":"ok"})"));
    EXPECT_FALSE(decodes_response(R"({"status":"failed"})"));
}

TEST(MessageResponseTest, NonStringCmdFails)
{
    EXPECT_FALSE(decodes_response(R"({"cmd":1,"status":"ok"})"));
}

TEST(MessageResponseTest, UnknownCmdFails)
{
    EXPECT_FALSE(decodes_response(R"({"cmd":"no_such_command","status":"ok"})"));
}

TEST(MessageResponseTest, MissingResultFails)
{
    EXPECT_FALSE(decodes_response(R"({"cmd":"ls","status":"ok"})"));
    EXPECT_FALSE(decodes_response(R"({"cmd":"stat","status":"ok","file_type":"file","size":1})"));
    EXPECT_FALSE(decodes_response(R"({"cmd":"df","status":"ok","capacity":1,"free":2})"));
    EXPECT_FALSE(decodes_response(R"({"cmd":"du","status":"ok"})"));
}

TEST(MessageResponseTest, UnknownFileTypeFails)
{
    EXPECT_FALSE(decodes_response(R"({"cmd":"stat","status":"ok","file_type":"no_such_type","size":1,"mtime":1})"));
}

TEST(MessageResponseTest, NonStringEntryFails)
{
    EXPECT_FALSE(decodes_response(R"({"cmd":"ls","status":"ok","entries":["a",1]})"));
}

TEST(MessageResponseTest, FailedIgnoresResults)
{
    EXPECT_TRUE(decodes_response(R"({"cmd":"du","status":"failed"})"));
}

TEST(MessageEncodingTest, Requests)
{
    EXPECT_TRUE(same_json(encode_request(LsCommand {"a"}).json,
                          R"({"cmd":"ls","path":"a"})"));

    EXPECT_TRUE(same_json(encode_request(ShowCommand {"f", 7}).json,
                          R"({"cmd":"show","path":"f","offset":7})"));

    EXPECT_TRUE(same_json(encode_request(WriteCommand {"f", {'x'}}).json,
                          R"({"cmd":"write","path":"f"})"));

    EXPECT_TRUE(same_json(encode_request(StatCommand {"f"}).json,
                          R"({"cmd":"stat","path":"f"})"));

    EXPECT_TRUE(same_json(encode_request(MkdirCommand {"d"}).json,
                          R"({"cmd":"mkdir","path":"d"})"));

    EXPECT_TRUE(same_json(encode_request(MvCommand {"a", "b"}).json,
                          R"({"cmd":"mv","src":"a","dst":"b"})"));

    EXPECT_TRUE(same_json(encode_request(RmCommand {"f"}).json,
                          R"({"cmd":"rm","path":"f"})"));

    EXPECT_TRUE(same_json(encode_request(DfCommand {}).json,
                          R"({"cmd":"df"})"));

    EXPECT_TRUE(same_json(encode_request(DuCommand {"a"}).json,
                          R"({"cmd":"du","path":"a"})"));
}

TEST(MessageEncodingTest, ResponsesWithoutResults)
{
    EXPECT_TRUE(same_json(encode_response(Response {Status::Ok, {}, {}, MkdirCommand::name}).json,
                          R"({"cmd":"mkdir","status":"ok"})"));

    EXPECT_TRUE(same_json(encode_response(Response {Status::MoreData, {}, {'x'}, ShowCommand::name}).json,
                          R"({"cmd":"show","status":"more_data"})"));

    EXPECT_TRUE(same_json(encode_response(Response {Status::Failed, {}, {}, RmCommand::name}).json,
                          R"({"cmd":"rm","status":"failed"})"));

    EXPECT_TRUE(same_json(encode_response(Response {Status::Invalid}).json,
                          R"({"status":"invalid"})"));
}

TEST(MessageEncodingTest, ResponsesWithResults)
{
    EXPECT_TRUE(same_json(encode_response(Response {Status::Ok, LsReply {{"d/", "f"}}, {}, LsCommand::name}).json,
                          R"({"cmd":"ls","status":"ok","entries":["d/","f"]})"));

    EXPECT_TRUE(same_json(encode_response(Response {Status::Ok, StatReply {EntryType::File, 3, 7}, {}, StatCommand::name}).json,
                          R"({"cmd":"stat","status":"ok","file_type":"file","size":3,"mtime":7})"));

    EXPECT_TRUE(same_json(encode_response(Response {Status::Ok, StatReply {EntryType::Directory, 0, 7}, {}, StatCommand::name}).json,
                          R"({"cmd":"stat","status":"ok","file_type":"directory","size":0,"mtime":7})"));

    EXPECT_TRUE(same_json(encode_response(Response {Status::Ok, DfReply {1, 2, 3}, {}, DfCommand::name}).json,
                          R"({"cmd":"df","status":"ok","capacity":1,"free":2,"available":3})"));

    EXPECT_TRUE(same_json(encode_response(Response {Status::Ok, DuReply {3}, {}, DuCommand::name}).json,
                          R"({"cmd":"du","status":"ok","size":3})"));
}
