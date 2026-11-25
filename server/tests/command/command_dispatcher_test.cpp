#include <filesystem>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "command/command_dispatcher.h"
#include "common/temp_dir_test.h"
#include "storage/file_tree.h"

using Status  = Response::Status;
using RawData = std::vector<char>;

class CommandDispatcherTest : public TempDirTest
{
protected:
    CommandDispatcher dispatcher {std::make_shared<FileTree>(this->dir)};
};

TEST_F(CommandDispatcherTest, LsReturnsNames)
{
    this->make_file("f");
    std::filesystem::create_directory(this->path("a"));

    const Response result = this->dispatcher.dispatch(LsCommand {""});

    ASSERT_EQ(result.status, Status::Ok);
    ASSERT_TRUE(std::holds_alternative<LsReply>(result.body));
    EXPECT_EQ(std::get<LsReply>(result.body).entries, (std::vector<std::string> {"a/", "f"}));
}

TEST_F(CommandDispatcherTest, ResponseCarriesCmd)
{
    EXPECT_EQ(this->dispatcher.dispatch(LsCommand {""}).cmd, LsCommand::name);
    EXPECT_EQ(this->dispatcher.dispatch(RmCommand {"missing"}).cmd, RmCommand::name);
}

TEST_F(CommandDispatcherTest, LsMissingFails)
{
    const Response result = this->dispatcher.dispatch(LsCommand {"missing"});

    EXPECT_EQ(result.status, Status::Failed);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
}

TEST_F(CommandDispatcherTest, ShowReturnsData)
{
    this->make_file("f", "abc");

    const Response result = this->dispatcher.dispatch(ShowCommand {"f"});

    ASSERT_EQ(result.status, Status::Ok);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
    EXPECT_EQ(result.payload, (RawData {'a', 'b', 'c'}));
}

TEST_F(CommandDispatcherTest, ShowLargeFileReturnsMoreData)
{
    this->make_file("f", std::string(FileTree::block_size + 1, 'x'));

    const Response result = this->dispatcher.dispatch(ShowCommand {"f"});

    ASSERT_EQ(result.status, Status::MoreData);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
    EXPECT_EQ(result.payload.size(), FileTree::block_size);
}

TEST_F(CommandDispatcherTest, ShowFromOffset)
{
    this->make_file("f", "abcdef");

    const Response result = this->dispatcher.dispatch(ShowCommand {"f", 2});

    ASSERT_EQ(result.status, Status::Ok);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
    EXPECT_EQ(result.payload, (RawData {'c', 'd', 'e', 'f'}));
}

TEST_F(CommandDispatcherTest, ShowMissingFails)
{
    const Response result = this->dispatcher.dispatch(ShowCommand {"missing"});

    EXPECT_EQ(result.status, Status::Failed);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
}

TEST_F(CommandDispatcherTest, WriteAppendsData)
{
    this->make_file("f", "abc");

    const Response result = this->dispatcher.dispatch(WriteCommand {"f", {'d', 'e', 'f'}});

    EXPECT_EQ(result.status, Status::Ok);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
    EXPECT_EQ(this->read_file("f"), "abcdef");
}

TEST_F(CommandDispatcherTest, WriteDirectoryFails)
{
    std::filesystem::create_directory(this->path("a"));

    const Response result = this->dispatcher.dispatch(WriteCommand {"a", {'a'}});

    EXPECT_EQ(result.status, Status::Failed);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
}

TEST_F(CommandDispatcherTest, StatReturnsInfo)
{
    this->make_file("f", "abc");

    const Response result = this->dispatcher.dispatch(StatCommand {"f"});

    ASSERT_EQ(result.status, Status::Ok);
    ASSERT_TRUE(std::holds_alternative<StatReply>(result.body));
    EXPECT_EQ(std::get<StatReply>(result.body).file_type, EntryType::File);
    EXPECT_EQ(std::get<StatReply>(result.body).size, 3u);
}

TEST_F(CommandDispatcherTest, StatMissingFails)
{
    const Response result = this->dispatcher.dispatch(StatCommand {"missing"});

    EXPECT_EQ(result.status, Status::Failed);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
}

TEST_F(CommandDispatcherTest, MkdirCreatesDirectory)
{
    const Response result = this->dispatcher.dispatch(MkdirCommand {"a"});

    EXPECT_EQ(result.status, Status::Ok);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
    EXPECT_TRUE(std::filesystem::is_directory(this->path("a")));
}

TEST_F(CommandDispatcherTest, MkdirExistingFails)
{
    std::filesystem::create_directory(this->path("a"));

    const Response result = this->dispatcher.dispatch(MkdirCommand {"a"});

    EXPECT_EQ(result.status, Status::Failed);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
}

TEST_F(CommandDispatcherTest, MvRenamesFile)
{
    this->make_file("f", "abc");

    const Response result = this->dispatcher.dispatch(MvCommand {"f", "g"});

    EXPECT_EQ(result.status, Status::Ok);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
    EXPECT_EQ(this->read_file("g"), "abc");
}

TEST_F(CommandDispatcherTest, MvMissingFails)
{
    const Response result = this->dispatcher.dispatch(MvCommand {"missing", "g"});

    EXPECT_EQ(result.status, Status::Failed);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
}

TEST_F(CommandDispatcherTest, RmRemovesFile)
{
    this->make_file("f");

    const Response result = this->dispatcher.dispatch(RmCommand {"f"});

    EXPECT_EQ(result.status, Status::Ok);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
    EXPECT_FALSE(std::filesystem::exists(this->path("f")));
}

TEST_F(CommandDispatcherTest, RmMissingFails)
{
    const Response result = this->dispatcher.dispatch(RmCommand {"missing"});

    EXPECT_EQ(result.status, Status::Failed);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
}

TEST_F(CommandDispatcherTest, DuReturnsUsage)
{
    this->make_file("f", "abc");

    const Response result = this->dispatcher.dispatch(DuCommand {"f"});

    ASSERT_EQ(result.status, Status::Ok);
    ASSERT_TRUE(std::holds_alternative<DuReply>(result.body));
    EXPECT_EQ(std::get<DuReply>(result.body).size, 3u);
}

TEST_F(CommandDispatcherTest, DuMissingFails)
{
    const Response result = this->dispatcher.dispatch(DuCommand {"missing"});

    EXPECT_EQ(result.status, Status::Failed);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(result.body));
}
