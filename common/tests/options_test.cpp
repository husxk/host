#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "options.h"

namespace
{

constexpr const char default_path[] = "default.json";

bool parse(Options &options, std::vector<std::string> args)
{
    args.insert(args.begin(), "prog");

    std::vector<char *> argv;

    for (std::string &arg : args)
    {
        argv.push_back(arg.data());
    }

    argv.push_back(nullptr);

    return options.parse(static_cast<int>(args.size()), argv.data());
}

} // namespace

TEST(OptionsTest, NoArgsUsesDefault)
{
    Options options(default_path);

    EXPECT_TRUE(parse(options, {}));
    EXPECT_EQ(options.get_config_path(), default_path);
}

TEST(OptionsTest, ConfigSeparateValue)
{
    Options options(default_path);

    EXPECT_TRUE(parse(options, {"--config", "a.json"}));
    EXPECT_EQ(options.get_config_path(), "a.json");
}

TEST(OptionsTest, ConfigEqualsValue)
{
    Options options(default_path);

    EXPECT_TRUE(parse(options, {"--config=a.json"}));
    EXPECT_EQ(options.get_config_path(), "a.json");
}

TEST(OptionsTest, LastConfigWins)
{
    Options options(default_path);

    EXPECT_TRUE(parse(options, {"--config", "a.json", "--config", "b.json"}));
    EXPECT_EQ(options.get_config_path(), "b.json");
}

TEST(OptionsTest, MissingValueFails)
{
    Options options(default_path);

    EXPECT_FALSE(parse(options, {"--config"}));
}

TEST(OptionsTest, UnknownLongOptionFails)
{
    Options options(default_path);

    EXPECT_FALSE(parse(options, {"--nope"}));
}

TEST(OptionsTest, UnknownShortOptionFails)
{
    Options options(default_path);

    EXPECT_FALSE(parse(options, {"-x"}));
}

TEST(OptionsTest, PositionalArgumentFails)
{
    Options options(default_path);

    EXPECT_FALSE(parse(options, {"extra"}));
}

TEST(OptionsTest, ParsesAgain)
{
    Options first(default_path);
    Options second(default_path);

    EXPECT_TRUE(parse(first, {"--config", "a.json"}));
    EXPECT_TRUE(parse(second, {"--config", "b.json"}));

    EXPECT_EQ(first.get_config_path(), "a.json");
    EXPECT_EQ(second.get_config_path(), "b.json");
}
