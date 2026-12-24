#pragma once

#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <print>
#include <string>
#include <stop_token>

#include "slipstream/messages/gcmd.hpp"
#include "slipstream/net/tcp_connection.hpp"
#include "slipstream/replay/csv_parser.hpp"
#include "slipstream/replay/csv_parse_error.hpp"
#include "slipstream/replay/replay.hpp"

namespace MdClient {

    inline int Run(
        const std::string& host,
        const std::uint16_t port,
        const std::filesystem::path& csv_path,
        const std::uint64_t speed = 1)
    {
        using namespace Slipstream::Replay;
        using namespace Slipstream::Net;
        using namespace Slipstream::Messages;

        CSVParser csv_parser{csv_path};
        if (const auto csv_init_result = csv_parser.Initialize(); csv_init_result.has_value()) {
            const auto& csv_init_error = csv_init_result.value();
            print_error(csv_init_error);
            return EXIT_FAILURE;
        }

        auto tcp_connect_result = TcpConnection::Connect(host.c_str(), port);
        if (!tcp_connect_result.has_value()) {
            const auto& tcp_connection_error = tcp_connect_result.error();
            print_error(tcp_connection_error);
            return EXIT_FAILURE;
        }

        const auto& tcp_connection = tcp_connect_result.value();
        const auto start = std::chrono::steady_clock::now();

        if (const auto replay_result =
            Replay<QuoteBody>(
                csv_parser,
                tcp_connection,
                start,
                std::stop_token{},
                speed);
            !replay_result.has_value())
        {
            const auto& replay_error = replay_result.error();

            // If the replay error is a TcpErrorResult and error code is EPIPE / ECONNRESET-> Clean shutdown
            if (const auto* tcp_error_result = std::get_if<std::optional<TcpErrorResult>>(&replay_error);
                tcp_error_result != nullptr
                && tcp_error_result->has_value()
                && IsPeerClosed(tcp_error_result->value()))
            {
                std::println("Server closed the connection.");
                return EXIT_SUCCESS;
            }

            print_replay_error<TcpConnection>(replay_error);

            return EXIT_FAILURE;
        }

        return EXIT_SUCCESS;

    }
}
