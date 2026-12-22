#pragma once

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <print>
#include <string_view>
#include <system_error>
#include <utility>

namespace Slipstream::Net {
    enum class TcpConnectionStep : std::uint8_t {
        Socket = 0,
        Address = 1,
        Connect = 2,
        Send = 3,
        Receive = 4,
        Shutdown = 5,
        Bind = 6,
        Listen = 7,
        SetSocketOptions = 8,
        Accept = 9,
    };

    [[nodiscard]] constexpr std::string_view describe(const TcpConnectionStep tcp_connection_step) noexcept {
        using enum TcpConnectionStep;
        switch (tcp_connection_step) {
            case Socket:            return "failed to create socket";
            case Address:           return "invalid host address";
            case Connect:           return "failed to connect to server";
            case Send:              return "failed to send data";
            case Receive:           return "failed to receive data";
            case Shutdown:          return "failed to shutdown";
            case Bind:              return "failed to bind";
            case Listen:            return "failed to listen";
            case SetSocketOptions:  return "failed to set socket options";
            case Accept:            return "failed to accept connection";
        }
        return "unknown connection step";
    }

    struct TcpErrorResult {
        TcpConnectionStep step;
        int error_number;
    };

    [[nodiscard]] inline bool IsPeerClosed(const TcpErrorResult& tcp_error) noexcept {
        return tcp_error.step == TcpConnectionStep::Send
            && (tcp_error.error_number == EPIPE
            || tcp_error.error_number == ECONNRESET);
    }

    inline void print_error(const TcpErrorResult& tcp_error) {
        const auto code = std::to_underlying(tcp_error.step);
        if (tcp_error.error_number != 0) {
            std::println(stderr, "TCP error: {}: {} (code {})",
                describe(tcp_error.step), std::system_category().message(tcp_error.error_number), code);
        } else {
            std::println(stderr, "TCP error: {} (code {})", describe(tcp_error.step), code);
        }
    }
}
