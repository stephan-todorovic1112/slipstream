#pragma once

#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>

#include "slipstream/messages/gcmd.hpp"
#include "slipstream/net/tcp_connection.hpp"
#include "slipstream/replay/csv_parser.hpp"
#include "slipstream/replay/csv_parse_error.hpp"
#include "slipstream/replay/replay.hpp"

namespace OEClient {

    [[nodiscard]] inline std::expected<Slipstream::Replay::CSVParser, int> InitializeParser(const std::filesystem::path& csv_path) {
        using namespace Slipstream::Replay;

        CSVParser csv_parser{csv_path};
        if (const auto csv_init_result = csv_parser.Initialize(); csv_init_result.has_value()) {
            const auto& csv_init_error = csv_init_result.value();
            print_error(csv_init_error);
            return std::unexpected{EXIT_FAILURE};
        }

        return csv_parser;
    }

    [[nodiscard]] inline std::expected<Slipstream::Net::TcpConnection, int> InitializeTcpConnection(const std::string& host, const std::uint16_t port) {
        using namespace Slipstream::Net;
        auto tcp_connect_result = TcpConnection::Connect(host.c_str(), port);
        if (!tcp_connect_result.has_value()) {
            const auto& tcp_connection_error = tcp_connect_result.error();
            print_error(tcp_connection_error);
            return std::unexpected{EXIT_FAILURE};
        }

        return std::move(tcp_connect_result.value());
    }

    inline int RunSender(const Slipstream::Net::TcpConnection& tcp_connection, Slipstream::Replay::CSVParser& csv_parser) {
        using namespace Slipstream::Replay;
        using namespace Slipstream::Net;
        using namespace Slipstream::Messages;

        const auto start = std::chrono::steady_clock::now();

        if (const auto replay_result = Replay<TradeBody>(csv_parser, tcp_connection,start);
            !replay_result.has_value()) {
                const auto& replay_error = replay_result.error();
                print_replay_error<TcpConnection>(replay_error);

                // Shutdown the socket if error is encountered during replay
                if (const auto shutdown_result = tcp_connection.Shutdown(); shutdown_result.has_value()) {
                    print_error(shutdown_result.value());
                }
                return EXIT_FAILURE;
            }

        return EXIT_SUCCESS;
    }

}
