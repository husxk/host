#include <optional>
#include <variant>

#include <gtest/gtest.h>

#include "command.h"

namespace
{

template <typename T>
void expect_command(const char *name)
{
    const std::optional<Command> command = make_command(name);

    ASSERT_TRUE(command.has_value()) << name;
    EXPECT_TRUE(std::holds_alternative<T>(*command)) << name;
}

} // namespace

TEST(CommandTest, MakesEveryCommand)
{
    expect_command<LsCommand>("ls");
    expect_command<ShowCommand>("show");
    expect_command<WriteCommand>("write");
    expect_command<StatCommand>("stat");
    expect_command<MkdirCommand>("mkdir");
    expect_command<MvCommand>("mv");
    expect_command<RmCommand>("rm");
    expect_command<DfCommand>("df");
    expect_command<DuCommand>("du");
}

TEST(CommandTest, UnknownNameFails)
{
    EXPECT_FALSE(make_command("no_such_command").has_value());
}

TEST(CommandTest, EmptyNameFails)
{
    EXPECT_FALSE(make_command("").has_value());
}

TEST(CommandTest, NameIsCaseSensitive)
{
    EXPECT_FALSE(make_command("LS").has_value());
}

TEST(CommandTest, PrefixDoesNotMatch)
{
    EXPECT_FALSE(make_command("l").has_value());
    EXPECT_FALSE(make_command("lss").has_value());
}
