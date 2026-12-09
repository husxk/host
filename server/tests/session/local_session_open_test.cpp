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

TEST_F(LocalSessionTest, OpenCreatesSocket)
{
    const std::optional<LocalSession> session = LocalSession::open(this->socket_path);

    ASSERT_TRUE(session.has_value());
    EXPECT_TRUE(std::filesystem::is_socket(this->socket_path));
}

TEST_F(LocalSessionTest, OpenSetsSocketMode)
{
    const std::optional<LocalSession> session = LocalSession::open(this->socket_path);

    ASSERT_TRUE(session.has_value());

    struct stat st {};

    ASSERT_EQ(::stat(this->socket_path.c_str(), &st), 0);
    EXPECT_EQ(st.st_mode & 0777, 0660);
}

TEST_F(LocalSessionTest, OpenStartsDisconnected)
{
    const std::optional<LocalSession> session = LocalSession::open(this->socket_path);

    ASSERT_TRUE(session.has_value());
    EXPECT_FALSE(session->connected());
    EXPECT_GE(session->fd(), 0);
    EXPECT_EQ(session->events(), POLLIN);
    EXPECT_FALSE(session->has_pending_output());
}

TEST_F(LocalSessionTest, DestructorRemovesSocket)
{
    {
        const std::optional<LocalSession> session = LocalSession::open(this->socket_path);

        ASSERT_TRUE(session.has_value());
    }

    EXPECT_FALSE(std::filesystem::exists(this->socket_path));
}

TEST_F(LocalSessionTest, OpenReplacesStaleSocket)
{
    make_stale_socket(this->socket_path);

    const std::optional<LocalSession> session = LocalSession::open(this->socket_path);

    EXPECT_TRUE(session.has_value());
}

TEST_F(LocalSessionTest, OpenFailsWhenInUse)
{
    const std::optional<LocalSession> first = LocalSession::open(this->socket_path);

    ASSERT_TRUE(first.has_value());
    EXPECT_FALSE(LocalSession::open(this->socket_path).has_value());
    EXPECT_TRUE(std::filesystem::is_socket(this->socket_path));
}

TEST_F(LocalSessionTest, OpenFailsOnRegularFile)
{
    this->make_file("s.sock", "data");

    EXPECT_FALSE(LocalSession::open(this->socket_path).has_value());
    EXPECT_EQ(this->read_file("s.sock"), "data");
}

TEST_F(LocalSessionTest, OpenFailsOnTooLongPath)
{
    EXPECT_FALSE(LocalSession::open(this->path(std::string(sizeof(sockaddr_un::sun_path), 'a'))).has_value());
}

TEST_F(LocalSessionTest, MoveTransfersSocketOwnership)
{
    std::optional<LocalSession> source = LocalSession::open(this->socket_path);

    ASSERT_TRUE(source.has_value());

    std::optional<LocalSession> target(std::move(*source));

    source.reset();

    EXPECT_TRUE(std::filesystem::is_socket(this->socket_path));
    EXPECT_GE(target->fd(), 0);

    target.reset();

    EXPECT_FALSE(std::filesystem::exists(this->socket_path));
}
