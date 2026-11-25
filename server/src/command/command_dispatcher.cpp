#include "command/command_dispatcher.h"

#include <cassert>
#include <chrono>
#include <utility>

namespace
{

using Status = Response::Status;

EntryType entry_type(FileInfo::Type type)
{
    return type == FileInfo::Type::Directory ? EntryType::Directory : EntryType::File;
}

std::uint64_t unix_seconds(std::chrono::system_clock::time_point time)
{
    return std::chrono::duration_cast<std::chrono::seconds>(time.time_since_epoch()).count();
}

} // namespace

CommandDispatcher::CommandDispatcher(std::shared_ptr<FileTree> tree)
    : tree(std::move(tree))
{
    assert(this->tree);
}

Response CommandDispatcher::dispatch(const Command &cmd)
{
    return std::visit(
        [this](const auto &c)
        {
            Response response = this->handle(c);

            response.cmd = c.name;

            return response;
        },
        cmd);
}

Response CommandDispatcher::handle(const LsCommand &cmd)
{
    auto names = this->tree->list(cmd.path);

    if (!names)
    {
        return {Status::Failed};
    }

    return {Status::Ok, LsReply {std::move(*names)}};
}

Response CommandDispatcher::handle(const ShowCommand &cmd)
{
    std::vector<char> data(FileTree::block_size);

    const FileTree::ReadResult read = this->tree->read(cmd.path, cmd.offset, data.data(), data.size());

    if (read.status == FileTree::ReadStatus::Error)
    {
        return {Status::Failed};
    }

    data.resize(read.n);

    const Status status = read.status == FileTree::ReadStatus::MoreData ? Status::MoreData : Status::Ok;

    return {status, {}, std::move(data)};
}

Response CommandDispatcher::handle(const WriteCommand &cmd)
{
    const FileTree::WriteResult write = this->tree->write(cmd.path, cmd.data.data(), cmd.data.size());

    return {write.status == FileTree::WriteStatus::Ok ? Status::Ok : Status::Failed};
}

Response CommandDispatcher::handle(const StatCommand &cmd)
{
    const std::optional<FileInfo> info = this->tree->stat(cmd.path);

    if (!info)
    {
        return {Status::Failed};
    }

    return {Status::Ok, StatReply {entry_type(info->type), info->size, unix_seconds(info->mtime)}};
}

Response CommandDispatcher::handle(const MkdirCommand &cmd)
{
    return {this->tree->mkdir(cmd.path) ? Status::Ok : Status::Failed};
}

Response CommandDispatcher::handle(const MvCommand &cmd)
{
    return {this->tree->mv(cmd.src, cmd.dst) ? Status::Ok : Status::Failed};
}

Response CommandDispatcher::handle(const RmCommand &cmd)
{
    return {this->tree->rm(cmd.path) ? Status::Ok : Status::Failed};
}

Response CommandDispatcher::handle(const DfCommand &)
{
    const std::optional<DiskInfo> info = this->tree->df();

    if (!info)
    {
        return {Status::Failed};
    }

    return {Status::Ok, DfReply {info->capacity, info->free, info->available}};
}

Response CommandDispatcher::handle(const DuCommand &cmd)
{
    const std::optional<UsageInfo> usage = this->tree->du(cmd.path);

    if (!usage)
    {
        return {Status::Failed};
    }

    return {Status::Ok, DuReply {usage->size}};
}
