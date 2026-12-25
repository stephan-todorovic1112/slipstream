#pragma once

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cerrno>
#include <expected>
#include <optional>
#include <span>
#include <utility>

#include "slipstream/net/tcp_error_result.hpp"

namespace Slipstream::Net {

    class TcpConnection {
    private:
        int sock_fd_;
        explicit TcpConnection(const int sockfd) : sock_fd_(sockfd) {}

        void TryStealFrom(TcpConnection&& other) noexcept {
            if (this == &other) {
                return;
            }

            if (sock_fd_ != - 1) {
                close(sock_fd_);
            }

            sock_fd_ = std::exchange(other.sock_fd_, - 1);
        }

        static int Flags() noexcept {
            int flags{0};
            flags |= MSG_NOSIGNAL;
            return flags;
        }
    public:
        TcpConnection() = delete;

        TcpConnection(const TcpConnection&) = delete;
        TcpConnection& operator=(const TcpConnection&) = delete;

        TcpConnection(TcpConnection&& other) noexcept : sock_fd_{std::exchange(other.sock_fd_, - 1)} {}

        TcpConnection& operator=(TcpConnection&& other) noexcept {
            TryStealFrom(std::move(other));
            return *this;
        };

        ~TcpConnection() {
            if (sock_fd_ != -1) {
                close(sock_fd_);
            }
        }

        static std::expected<TcpConnection, TcpErrorResult> Connect(const char* host, const std::uint16_t port) {
            const int sockfd = socket(AF_INET, SOCK_STREAM, 0);
            if (sockfd < 0) {
                const int error_number = errno;
                return std::unexpected{TcpErrorResult {.step = TcpConnectionStep::Socket, .error_number = error_number}};
            }

            int flag = 1;
            if (const int rv = setsockopt(sockfd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag)); rv < 0) {
                const int error_number = errno;
                close(sockfd);
                return std::unexpected{
                    TcpErrorResult{.step = TcpConnectionStep::SetSocketOptions, .error_number = error_number}};
            }

            sockaddr_in address{};
            address.sin_family = AF_INET; // IPv4

            if (const int rv = inet_pton(AF_INET, host, &address.sin_addr); rv != 1) {
                close(sockfd);
                return std::unexpected{TcpErrorResult {.step = TcpConnectionStep::Address, .error_number = 0}};
            }

            address.sin_port = htons(port);

            if (const int rv = connect(sockfd, reinterpret_cast<sockaddr*>(&address), sizeof(address)); rv < 0) {
                const int error_number = errno;
                close(sockfd);
                return std::unexpected{TcpErrorResult {.step = TcpConnectionStep::Connect, .error_number = error_number}};
            }

            return TcpConnection{sockfd};

        }

        static TcpConnection CreateFromSocket(const int connected_fd) {
            assert(connected_fd != -1);
            return TcpConnection{connected_fd};
        }

        [[nodiscard]] std::optional<TcpErrorResult> Send(const std::span<const std::byte> data) const {

            std::size_t total_bytes_sent{0};
            std::size_t bytes_remaining{data.size()};
            const int flags = Flags();

            while (total_bytes_sent < data.size()) {
                const ssize_t n_bytes = send(sock_fd_, data.data() + total_bytes_sent, bytes_remaining, flags);
                if (n_bytes == -1) {
                    const int error_number = errno;

                    // EINTR indicates a signal interrupted the call BEFORE transmission
                    // so we need to retransmit the bytes (nothing was sent)
                    if (error_number == EINTR) {
                        continue;
                    }

                    // Any other error_number should be a critical failure
                    return TcpErrorResult {.step = TcpConnectionStep::Send, .error_number = error_number};
                }
                const auto bytes_sent = static_cast<std::size_t>(n_bytes);
                total_bytes_sent += bytes_sent;
                bytes_remaining -= bytes_sent;
            }

            return std::nullopt;

        }

        [[nodiscard]] std::expected<std::size_t, TcpErrorResult> Receive(std::span<std::byte> buffer) const {
            // Empty buffer requests 0 bytes from recv() which returns 0
            // indistinguishable from closed connection
            assert(!buffer.empty());

            // Need to retry if a signal interrupted the recv() call (i.e. errno = EINTR)
            while (true) {
                const ssize_t bytes_received = recv(sock_fd_, buffer.data(), buffer.size(), 0);
                if (bytes_received == -1) {
                    const int error_number = errno;
                    if (error_number == EINTR) {
                        continue;
                    }
                    return std::unexpected{TcpErrorResult {.step = TcpConnectionStep::Receive, .error_number = error_number}};
                }
                return static_cast<std::size_t>(bytes_received);
            }

        }

        // OE Client will use two threads to send / receive on the same socket, if sending thread encounters
        // an error, it will shutdown the socket
        [[nodiscard]] std::optional<TcpErrorResult> Shutdown(const int how = SHUT_RDWR) const noexcept {
            if (const int shutdown_result = shutdown(sock_fd_, how); shutdown_result != 0) {
                const int error_number = errno;
                return TcpErrorResult{.step = TcpConnectionStep::Shutdown, .error_number = error_number};
            }
            return std::nullopt;
        }

        [[nodiscard]] int Get() const noexcept {
            return sock_fd_;
        }
    };
}
