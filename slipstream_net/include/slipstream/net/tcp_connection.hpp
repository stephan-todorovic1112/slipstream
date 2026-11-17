#pragma once

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstring>
#include <cstdint>
#include <cerrno>
#include <expected>
#include <utility>

namespace Slipstream::Net {

    enum class TcpConnectionStep : std::uint8_t {
        Socket = 0,
        Address = 1,
        Connect = 2,
    };

    struct TcpErrorResult {
        TcpConnectionStep step;
        int error_number;
    };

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
    };
}
