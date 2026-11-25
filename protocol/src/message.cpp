#include "message.h"

#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "json_document.h"

namespace
{

struct RequestEncoder
{
    JsonDocument      &json;
    std::vector<char> &payload;

    void operator()(const LsCommand &command) const
    {
        this->json.add("path", command.path);
    }

    void operator()(const ShowCommand &command) const
    {
        this->json.add("path", command.path);
        this->json.add("offset", command.offset);
    }

    void operator()(const WriteCommand &command) const
    {
        this->json.add("path", command.path);
        this->payload = command.data;
    }

    void operator()(const StatCommand &command) const
    {
        this->json.add("path", command.path);
    }

    void operator()(const MkdirCommand &command) const
    {
        this->json.add("path", command.path);
    }

    void operator()(const MvCommand &command) const
    {
        this->json.add("src", command.src);
        this->json.add("dst", command.dst);
    }

    void operator()(const RmCommand &command) const
    {
        this->json.add("path", command.path);
    }

    void operator()(const DfCommand &) const
    {
    }

    void operator()(const DuCommand &command) const
    {
        this->json.add("path", command.path);
    }
};

struct RequestDecoder
{
    const JsonDocument &json;
    const Frame        &frame;

    bool operator()(LsCommand &command) const
    {
        return this->json.get_string("path", command.path);
    }

    bool operator()(ShowCommand &command) const
    {
        if (!this->json.get_string("path", command.path))
        {
            return false;
        }

        return !this->json.has("offset") || this->json.get_uint64("offset", command.offset);
    }

    bool operator()(WriteCommand &command) const
    {
        if (!this->json.get_string("path", command.path))
        {
            return false;
        }

        command.data = this->frame.payload;

        return true;
    }

    bool operator()(StatCommand &command) const
    {
        return this->json.get_string("path", command.path);
    }

    bool operator()(MkdirCommand &command) const
    {
        return this->json.get_string("path", command.path);
    }

    bool operator()(MvCommand &command) const
    {
        return this->json.get_string("src", command.src) && this->json.get_string("dst", command.dst);
    }

    bool operator()(RmCommand &command) const
    {
        return this->json.get_string("path", command.path);
    }

    bool operator()(DfCommand &) const
    {
        return true;
    }

    bool operator()(DuCommand &command) const
    {
        return this->json.get_string("path", command.path);
    }
};

const char *status_name(Response::Status status)
{
    switch (status)
    {
    case Response::Status::Ok:
        return "ok";
    case Response::Status::MoreData:
        return "more_data";
    case Response::Status::Failed:
        return "failed";
    case Response::Status::Invalid:
        return "invalid";
    }

    return "failed";
}

const char *type_name(EntryType type)
{
    return type == EntryType::Directory ? "directory" : "file";
}

struct ResponseEncoder
{
    JsonDocument &json;

    void operator()(std::monostate) const
    {
    }

    void operator()(const LsReply &ls) const
    {
        this->json.add("entries", ls.entries);
    }

    void operator()(const StatReply &stat) const
    {
        this->json.add("file_type", type_name(stat.file_type));
        this->json.add("size", stat.size);
        this->json.add("mtime", stat.mtime);
    }

    void operator()(const DfReply &df) const
    {
        this->json.add("capacity", df.capacity);
        this->json.add("free", df.free);
        this->json.add("available", df.available);
    }

    void operator()(const DuReply &du) const
    {
        this->json.add("size", du.size);
    }
};

std::optional<Response::Status> parse_status(const std::string &name)
{
    if (name == "ok")
    {
        return Response::Status::Ok;
    }

    if (name == "more_data")
    {
        return Response::Status::MoreData;
    }

    if (name == "failed")
    {
        return Response::Status::Failed;
    }

    if (name == "invalid")
    {
        return Response::Status::Invalid;
    }

    return std::nullopt;
}

std::optional<EntryType> parse_type(const std::string &name)
{
    if (name == "file")
    {
        return EntryType::File;
    }

    if (name == "directory")
    {
        return EntryType::Directory;
    }

    return std::nullopt;
}

struct ResponseDecoder
{
    const JsonDocument &json;

    template <typename T>
    std::optional<Response::Body> operator()(const T &) const
    {
        return std::monostate {};
    }

    std::optional<Response::Body> operator()(const LsCommand &) const
    {
        LsReply ls;

        if (!this->json.get_string_array("entries", ls.entries))
        {
            return std::nullopt;
        }

        return ls;
    }

    std::optional<Response::Body> operator()(const StatCommand &) const
    {
        std::string name;
        StatReply   stat {};

        if (!this->json.get_string("file_type", name) || !this->json.get_uint64("size", stat.size) ||
            !this->json.get_uint64("mtime", stat.mtime))
        {
            return std::nullopt;
        }

        const std::optional<EntryType> type = parse_type(name);

        if (!type)
        {
            return std::nullopt;
        }

        stat.file_type = *type;

        return stat;
    }

    std::optional<Response::Body> operator()(const DfCommand &) const
    {
        DfReply df {};

        if (!this->json.get_uint64("capacity", df.capacity) || !this->json.get_uint64("free", df.free) ||
            !this->json.get_uint64("available", df.available))
        {
            return std::nullopt;
        }

        return df;
    }

    std::optional<Response::Body> operator()(const DuCommand &) const
    {
        DuReply du {};

        if (!this->json.get_uint64("size", du.size))
        {
            return std::nullopt;
        }

        return du;
    }
};

} // namespace

Frame encode_request(const Command &command)
{
    JsonDocument      json;
    std::vector<char> payload;

    json.reset_object();
    json.add("cmd", std::visit([](const auto &c) { return c.name; }, command));
    std::visit(RequestEncoder {json, payload}, command);

    return {json.to_string(), std::move(payload)};
}

std::optional<Command> decode_request(const Frame &frame)
{
    JsonDocument json;
    std::string  name;

    if (!json.parse_string(frame.json) || !json.get_string("cmd", name))
    {
        return std::nullopt;
    }

    std::optional<Command> command = make_command(name);

    if (!command || !std::visit(RequestDecoder {json, frame}, *command))
    {
        return std::nullopt;
    }

    return command;
}

Frame encode_response(const Response &response)
{
    JsonDocument json;

    json.reset_object();

    if (response.status != Response::Status::Invalid)
    {
        json.add("cmd", response.cmd);
    }

    json.add("status", status_name(response.status));
    std::visit(ResponseEncoder {json}, response.body);

    return {json.to_string(), response.payload};
}

std::optional<Response> decode_response(const Frame &frame)
{
    JsonDocument json;
    std::string  name;

    if (!json.parse_string(frame.json) || !json.get_string("status", name))
    {
        return std::nullopt;
    }

    const std::optional<Response::Status> status = parse_status(name);

    if (!status)
    {
        return std::nullopt;
    }

    if (*status == Response::Status::Invalid)
    {
        return Response {*status};
    }

    std::string cmd;

    if (!json.get_string("cmd", cmd))
    {
        return std::nullopt;
    }

    const std::optional<Command> command = make_command(cmd);

    if (!command)
    {
        return std::nullopt;
    }

    if (*status == Response::Status::Failed)
    {
        return Response {*status, {}, {}, std::move(cmd)};
    }

    std::optional<Response::Body> body = std::visit(ResponseDecoder {json}, *command);

    if (!body)
    {
        return std::nullopt;
    }

    return Response {*status, std::move(*body), frame.payload, std::move(cmd)};
}
