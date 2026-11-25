#include <optional>
#include <variant>

#include <gtest/gtest.h>

#include "command.h"

namespace
{

template <typename T>
void expect_command()
{
    const std::optional<Command> command = make_command(T::name);

    ASSERT_TRUE(command.has_value()) << T::name;
    EXPECT_TRUE(std::holds_alternative<T>(*command)) << T::name;
}

} // namespace

TEST(CommandTest, MakesEveryCommand)
{
    expect_command<LsCommand>();
    expect_command<ShowCommand>();
    expect_command<WriteCommand>();
    expect_command<StatCommand>();
    expect_command<MkdirCommand>();
    expect_command<MvCommand>();
    expect_command<RmCommand>();
    expect_command<DfCommand>();
    expect_command<DuCommand>();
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
