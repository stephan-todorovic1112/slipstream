#include <gtest/gtest.h>

#include <cerrno>
#include <type_traits>

#include "slipstream/net/tcp_connection.hpp"

static_assert(!std::is_copy_constructible_v<Slipstream::Net::TcpConnection>);
static_assert(!std::is_copy_assignable_v<Slipstream::Net::TcpConnection>);
static_assert(std::is_nothrow_move_constructible_v<Slipstream::Net::TcpConnection>);
static_assert(std::is_nothrow_move_assignable_v<Slipstream::Net::TcpConnection>);
static_assert(!std::is_default_constructible_v<Slipstream::Net::TcpConnection>);

TEST(TcpConnectionTest, GarbageAddressFails) {
    using namespace Slipstream::Net;

    auto result = TcpConnection::Connect("abc", 8000);

    ASSERT_FALSE(result.has_value());

    auto [step, error_number] = result.error();

    ASSERT_EQ(step, TcpConnectionStep::Address);
    ASSERT_EQ(error_number, 0);
}

TEST(TcpConnectionTest, NoListenerConnectionRefused) {
    using namespace Slipstream::Net;

    auto result = TcpConnection::Connect("127.0.0.1", 32865);

    ASSERT_FALSE(result.has_value());

    auto [step, error_number] = result.error();

    ASSERT_EQ(step, TcpConnectionStep::Connect);
    ASSERT_EQ(error_number, ECONNREFUSED);
}
