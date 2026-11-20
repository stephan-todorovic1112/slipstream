#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cerrno>
#include <type_traits>

#include "net_connection_wrapper.hpp"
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

    auto result = TcpConnection::Connect("127.0.0.1", 21865);

    ASSERT_FALSE(result.has_value());

    auto [step, error_number] = result.error();

    ASSERT_EQ(step, TcpConnectionStep::Connect);
    ASSERT_EQ(error_number, ECONNREFUSED);
}

TEST(TcpConnectionTest, SendSucceeds) {
    using namespace Slipstream::Net;

    // Request an IPv4 TCP socket file descriptor
    const auto socket_fd = NetConnectionWrapper{socket(AF_INET, SOCK_STREAM, 0)};
    ASSERT_NE(socket_fd.Get(), -1);

    // Fill in the address information
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(0);
    ASSERT_EQ(inet_pton(AF_INET, "127.0.0.1", &address.sin_addr), 1);

    // Bind to the socket
    ASSERT_EQ(bind(socket_fd.Get(),reinterpret_cast<sockaddr*>(&address), sizeof(address)),0);

    // Get the Port
    sockaddr_in bound_address{};
    socklen_t bound_address_length = sizeof(bound_address);
    ASSERT_EQ(getsockname(socket_fd.Get(), reinterpret_cast<sockaddr*>(&bound_address), &bound_address_length), 0);
    const std::uint16_t port = ntohs(bound_address.sin_port);

    // Listen
    ASSERT_NE(listen(socket_fd.Get(),10),-1);

    // Connect
    auto result = TcpConnection::Connect("127.0.0.1", port);
    ASSERT_TRUE(result.has_value());
    const auto connection = std::move(result.value());

    // Accept
    sockaddr_storage peer_info{};
    socklen_t peer_info_length = sizeof(peer_info);
    const auto peer_fd = NetConnectionWrapper{
        accept(socket_fd.Get(), reinterpret_cast<sockaddr*>(&peer_info), &peer_info_length)
    };
    ASSERT_NE(peer_fd.Get(), -1);

    // Send Unique Bytes through TcpConnection
    constexpr std::array expected_bytes {
        std::byte{0x01},std::byte{0x02},std::byte{0x03},std::byte{0x04},std::byte{0x05},
        std::byte{0x06},std::byte{0x07},std::byte{0x08},std::byte{0x09},std::byte{0x0A},
    };

    const auto send_result = connection.Send(expected_bytes);
    ASSERT_FALSE(send_result.has_value());

    // Call recv() until we get all expected_bytes.size()
    std::array<std::byte,expected_bytes.size()> receive_buffer{};
    std::size_t bytes_received{0};

    while (bytes_received < expected_bytes.size()) {
        const std::size_t bytes_needed = expected_bytes.size() - bytes_received;
        const ssize_t n_bytes = recv(peer_fd.Get(),
            receive_buffer.data() + bytes_received, bytes_needed, MSG_WAITALL);
        ASSERT_GT(n_bytes, 0);
        bytes_received += static_cast<std::size_t>(n_bytes);
    }

    // ASSERT we received exactly what was sent
    EXPECT_THAT(receive_buffer, testing::ElementsAreArray(expected_bytes));
}
