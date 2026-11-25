#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

enum class EntryType
{
    File,
    Directory,
};

struct LsReply
{
    std::vector<std::string> entries;
};

struct StatReply
{
    EntryType     file_type;
    std::uint64_t size;
    std::uint64_t mtime;
};

struct DfReply
{
    std::uint64_t capacity;
    std::uint64_t free;
    std::uint64_t available;
};

struct DuReply
{
    std::uint64_t size;
};

struct Response
{
    enum class Status
    {
        Ok,
        MoreData,
        Failed,
        Invalid,
    };

    using Body = std::variant<std::monostate, LsReply, StatReply, DfReply, DuReply>;

    Status            status;
    Body              body {};
    std::vector<char> payload {};
    std::string       cmd {};
};
