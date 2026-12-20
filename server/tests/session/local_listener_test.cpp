#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "session/local_session_common.h"

namespace
{

void make_stale_socket(const std::filesystem::path &path)
{
    sockaddr_un addr {};
    addr.sun_family = AF_UNIX;
    std::strncpy(addr.sun_path, path.c_str(), sizeof(addr.sun_path) - 1);

    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);

    ASSERT_GE(fd, 0);
    ASSERT_EQ(::bind(fd, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)), 0);

    ::close(fd);
}

} // namespace

class LocalListenerTest : public LocalSocketTest
{
};

TEST_F(LocalListenerTest, OpenCreatesSocket)
{
    const std::optional<LocalListener> listener = LocalListener::open(this->socket_path);

    ASSERT_TRUE(listener.has_value());
    EXPECT_TRUE(std::filesystem::is_socket(this->socket_path));
    EXPECT_GE(listener->fd(), 0);
}

TEST_F(LocalListenerTest, OpenSetsSocketMode)
{
    const std::optional<LocalListener> listener = LocalListener::open(this->socket_path);

    ASSERT_TRUE(listener.has_value());

    struct stat st {};

    ASSERT_EQ(::stat(this->socket_path.c_str(), &st), 0);
    EXPECT_EQ(st.st_mode & 0777, 0660);
}

TEST_F(LocalListenerTest, DestructorRemovesSocket)
{
    {
        const std::optional<LocalListener> listener = LocalListener::open(this->socket_path);

        ASSERT_TRUE(listener.has_value());
    }

    EXPECT_FALSE(std::filesystem::exists(this->socket_path));
}

TEST_F(LocalListenerTest, OpenReplacesStaleSocket)
{
    make_stale_socket(this->socket_path);

    std::optional<LocalListener> listener = LocalListener::open(this->socket_path);

    ASSERT_TRUE(listener.has_value());

    this->connect_client();

    ASSERT_TRUE(wait_ready(listener->fd(), POLLIN));
    EXPECT_TRUE(listener->accept(this->dispatcher).has_value());
}

TEST_F(LocalListenerTest, OpenFailsWhenInUse)
{
    const std::optional<LocalListener> first = LocalListener::open(this->socket_path);

    ASSERT_TRUE(first.has_value());
    EXPECT_FALSE(LocalListener::open(this->socket_path).has_value());
    EXPECT_TRUE(std::filesystem::is_socket(this->socket_path));
}

TEST_F(LocalListenerTest, OpenFailsOnRegularFile)
{
    this->make_file("s.sock", "data");

    EXPECT_FALSE(LocalListener::open(this->socket_path).has_value());
    EXPECT_EQ(this->read_file("s.sock"), "data");
}

TEST_F(LocalListenerTest, OpenFailsOnTooLongPath)
{
    EXPECT_FALSE(LocalListener::open(this->path(std::string(sizeof(sockaddr_un::sun_path), 'a'))).has_value());
}

TEST_F(LocalListenerTest, MoveTransfersSocketOwnership)
{
    std::optional<LocalListener> source = LocalListener::open(this->socket_path);

    ASSERT_TRUE(source.has_value());

    std::optional<LocalListener> target(std::move(*source));

    source.reset();

    EXPECT_TRUE(std::filesystem::is_socket(this->socket_path));
    EXPECT_GE(target->fd(), 0);

    target.reset();

    EXPECT_FALSE(std::filesystem::exists(this->socket_path));
}

TEST_F(LocalListenerTest, AcceptWithoutClientReturnsNothing)
{
    std::optional<LocalListener> listener = LocalListener::open(this->socket_path);

    ASSERT_TRUE(listener.has_value());
    EXPECT_FALSE(listener->accept(this->dispatcher).has_value());
}

TEST_F(LocalListenerTest, AcceptReturnsConnectedSession)
{
    std::optional<LocalListener> listener = LocalListener::open(this->socket_path);

    ASSERT_TRUE(listener.has_value());

    this->connect_client();

    ASSERT_TRUE(wait_ready(listener->fd(), POLLIN));

    const std::optional<LocalSession> session = listener->accept(this->dispatcher);

    ASSERT_TRUE(session.has_value());
    EXPECT_TRUE(session->connected());
    EXPECT_GE(session->fd(), 0);
    EXPECT_NE(session->fd(), listener->fd());
    EXPECT_EQ(session->events(), POLLIN);
}

TEST_F(LocalListenerTest, AcceptsMultipleClients)
{
    std::optional<LocalListener> listener = LocalListener::open(this->socket_path);

    ASSERT_TRUE(listener.has_value());

    this->connect_client();
    this->connect_client();

    ASSERT_TRUE(wait_ready(listener->fd(), POLLIN));

    const std::optional<LocalSession> first  = listener->accept(this->dispatcher);
    const std::optional<LocalSession> second = listener->accept(this->dispatcher);

    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    EXPECT_NE(first->fd(), second->fd());
}
