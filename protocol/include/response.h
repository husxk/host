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

struct StatReply
{
    EntryType     type;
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
    };

    using Names = std::vector<std::string>;
    using Body  = std::variant<std::monostate, Names, StatReply, DfReply, DuReply>;

    Status            status;
    Body              body {};
    std::vector<char> payload {};
};
