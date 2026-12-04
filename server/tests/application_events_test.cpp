#include <cerrno>
#include <optional>
#include <utility>

#include <gtest/gtest.h>

#include <poll.h>
#include <signal.h>

#include "application_events.h"

using Event = ApplicationEvents::Event;

namespace
{

constexpr int wait_timeout_ms = 1000;

ApplicationEvents *handler_events = nullptr;

void on_signal(int)
{
    handler_events->post(Event::Stop);
}

bool readable(const ApplicationEvents &events, int timeout_ms)
{
    pollfd pfd {events.read_fd(), POLLIN, 0};

    return ::poll(&pfd, 1, timeout_ms) > 0;
}

} // namespace

class ApplicationEventsTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        std::optional<ApplicationEvents> opened = ApplicationEvents::open();

        ASSERT_TRUE(opened.has_value());
        this->events.emplace(std::move(*opened));
    }

    std::optional<ApplicationEvents> events;
};

TEST_F(ApplicationEventsTest, OpenCreatesFd)
{
    EXPECT_GE(this->events->read_fd(), 0);
}

TEST_F(ApplicationEventsTest, NextWithoutEventReturnsNothing)
{
    EXPECT_FALSE(readable(*this->events, 0));
    EXPECT_FALSE(this->events->next().has_value());
}

TEST_F(ApplicationEventsTest, PostedEventIsReadable)
{
    this->events->post(Event::Stop);

    ASSERT_TRUE(readable(*this->events, wait_timeout_ms));
    EXPECT_EQ(this->events->next(), Event::Stop);
    EXPECT_FALSE(this->events->next().has_value());
}

TEST_F(ApplicationEventsTest, EachPostIsOneEvent)
{
    this->events->post(Event::Stop);
    this->events->post(Event::Stop);

    EXPECT_EQ(this->events->next(), Event::Stop);
    EXPECT_EQ(this->events->next(), Event::Stop);
    EXPECT_FALSE(this->events->next().has_value());
}

TEST_F(ApplicationEventsTest, PostPreservesErrno)
{
    errno = EINVAL;

    this->events->post(Event::Stop);

    EXPECT_EQ(errno, EINVAL);
}

TEST_F(ApplicationEventsTest, MoveTransfersPipe)
{
    const int               fd = this->events->read_fd();
    const ApplicationEvents moved(std::move(*this->events));

    EXPECT_EQ(moved.read_fd(), fd);
    EXPECT_EQ(this->events->read_fd(), -1);
}
