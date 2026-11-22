#pragma once

#include <memory>

#include "command.h"
#include "response.h"
#include "storage/file_tree.h"

class CommandDispatcher
{
public:
    CommandDispatcher() = delete;
    explicit CommandDispatcher(std::shared_ptr<FileTree> tree);

    Response dispatch(const Command &cmd);

private:
    Response handle(const LsCommand &cmd);
    Response handle(const ShowCommand &cmd);
    Response handle(const WriteCommand &cmd);
    Response handle(const StatCommand &cmd);
    Response handle(const MkdirCommand &cmd);
    Response handle(const MvCommand &cmd);
    Response handle(const RmCommand &cmd);
    Response handle(const DfCommand &cmd);
    Response handle(const DuCommand &cmd);

    std::shared_ptr<FileTree> tree;
};
