#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cerrno>
#include <cstdint>
#include <expected>
#include <utility>

#include "slipstream/net/tcp_connection.hpp"
#include "slipstream/net/tcp_error_result.hpp"

namespace Slipstream::Net {
    class Listener {
    private:
        TcpConnection connection_;
        static constexpr int MaxConnectionBacklog = 10;

        explicit Listener(TcpConnection connection) : connection_(std::move(connection)) {}

    public:
        static std::expected<Listener, TcpErrorResult> Create(const char* host, const std::uint16_t port) {
            // Need to create socket manually since TcpConnection::Connect() will
            // call connect() but we want to bind() -> listen()
            const int sockfd = socket(AF_INET, SOCK_STREAM, 0);

            if (sockfd < 0) {
                const int error_number = errno;
                return std::unexpected{TcpErrorResult{.step = TcpConnectionStep::Socket, .error_number = error_number}};
            }

            // Wrap the sockfd in TcpConnection for RAII
            auto connection = TcpConnection::CreateFromSocket(sockfd);

            // Set SO_REUSEADDR in case we restart server (avoids EADDRINUSE)
            int opt = 1;
            if (const int rv = setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)); rv < 0) {
                const int error_number = errno;
                return std::unexpected{
                    TcpErrorResult{.step = TcpConnectionStep::SetSocketOptions, .error_number = error_number}};
            }

            int flag = 1;
            if (const int rv = setsockopt(sockfd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag)); rv < 0) {
                const int error_number = errno;
                return std::unexpected{
                    TcpErrorResult{.step = TcpConnectionStep::SetSocketOptions, .error_number = error_number}};
            }

            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_port = htons(port);

            if (const int rv = inet_pton(AF_INET, host, &address.sin_addr); rv != 1) {
                return std::unexpected{TcpErrorResult{.step = TcpConnectionStep::Address, .error_number = 0}};
            }

            if (const int rv = bind(sockfd, reinterpret_cast<sockaddr*>(&address), sizeof(address)); rv < 0) {
                const int error_number = errno;
                return std::unexpected{TcpErrorResult{.step = TcpConnectionStep::Bind, .error_number = error_number}};
            }

            if (const int rv = listen(sockfd, MaxConnectionBacklog); rv < 0) {
                const int error_number = errno;
                return std::unexpected{TcpErrorResult{.step = TcpConnectionStep::Listen, .error_number = error_number}};
            }

            return Listener{std::move(connection)};
        }

        [[nodiscard]] std::expected<TcpConnection, TcpErrorResult> Accept() const {
            while (true) {
                const int peer_fd = accept(connection_.Get(), nullptr, nullptr);

                if (peer_fd >= 0) {
                    return TcpConnection::CreateFromSocket(peer_fd);
                }

                const int error_number = errno;
                if (error_number == EINTR) {
                    continue;
                }
                return std::unexpected{TcpErrorResult{.step = TcpConnectionStep::Accept, .error_number = error_number}};
            }
        }

        [[nodiscard]] int Get() const { return connection_.Get(); }
    };

}  // namespace Slipstream::Net
