#pragma once

#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <print>
#include <string>
#include <utility>
#include <variant>

#include "slipstream/codec/frame_accumulator.hpp"
#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"
#include "slipstream/net/tcp_connection.hpp"
#include "slipstream/replay/csv_parser.hpp"
#include "slipstream/replay/csv_parse_error.hpp"
#include "slipstream/replay/replay.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/net/latency_recorder.hpp"
#include "trade_metrics.hpp"
#include "timing_sender.hpp"

namespace OEClient {

    inline void HandleNewOrder(
        const Slipstream::Messages::NewOrderBody& new_order,
        Slipstream::Concurrency::SPSCQueue<TradeMetrics>& trade_metrics_queue,
        Slipstream::Net::LatencyRecorder& latency_recorder)
    {
        TradeMetrics metric{};
        while (trade_metrics_queue.pop(metric)) {
            if (metric.trade_id == new_order.trade_id) {
                const auto now = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count();

                const auto elapsed_ns = now - metric.send_time;
                latency_recorder.Insert(elapsed_ns);
                break;
            }
        }
        std::println("New Order for trade: {} was {}",new_order.trade_id, std::to_underlying(new_order.status));
    }

    inline void HandleHeartbeat(const Slipstream::Messages::HeartbeatBody& heartbeat) {
        std::println("Heartbeat sent at {}", heartbeat.ts_ns);
    }

    inline void HandleSessionControl(const Slipstream::Messages::SessionControlBody& session_control) {
        std::println("Session Control sent at {} with value {}", session_control.ts_ns, describe(session_control.state));
    }

    inline void TryShutdownConnection(const Slipstream::Net::TcpConnection& tcp_connection) {
        if (const auto shutdown_result = tcp_connection.Shutdown(); shutdown_result.has_value()) {
            print_error(shutdown_result.value());
        }
    }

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

    inline void PrintLatencyMetrics(Slipstream::Net::LatencyRecorder& latency_recorder) {
        constexpr std::size_t PrintWidth = 22;

        const auto percentiles = latency_recorder.Percentiles();

        if (!percentiles.has_value()) {
            std::println("No latency samples");
            return;
        }
        std::println("{:<{}}{:.2f} us", "trade-to-order p50", PrintWidth,
                 static_cast<double>(percentiles->p50) / 1000.0);

        std::println("{:<{}}{:.2f} us", "trade-to-order p99", PrintWidth,
                     static_cast<double>(percentiles->p99) / 1000.0);

        std::println("{:<{}}{:.2f} us", "trade-to-order p99.9", PrintWidth,
                     static_cast<double>(percentiles->p999) / 1000.0);
        std::println("{:<{}}{}", "latency samples", PrintWidth, percentiles->sample_size);
        std::println("{:<{}}{}", "latency dropped", PrintWidth, percentiles->dropped_count);
    }

    inline int RunSender(
        Slipstream::Concurrency::SPSCQueue<TradeMetrics>& trade_metrics_queue,
        const Slipstream::Net::TcpConnection& tcp_connection,
        Slipstream::Replay::CSVParser& csv_parser,
        const std::stop_token& stoken,
        const std::uint64_t speed)
    {
        using namespace Slipstream::Replay;
        using namespace Slipstream::Net;
        using namespace Slipstream::Messages;

        TimingSender timed_sender{tcp_connection, trade_metrics_queue};

        const auto start = std::chrono::steady_clock::now();

        if (const auto replay_result = Replay<TradeBody>(csv_parser, timed_sender, start, stoken,speed);
            !replay_result.has_value())
        {
            const auto& replay_error = replay_result.error();
            print_replay_error<TcpConnection>(replay_error);

            // Shutdown the socket if error is encountered during replay
            TryShutdownConnection(tcp_connection);
            std::println("Lost Sample Count : {}", timed_sender.GetLostSampleCount());
            return EXIT_FAILURE;
        }
        std::println("Lost Sample Count : {}", timed_sender.GetLostSampleCount());

        return EXIT_SUCCESS;
    }

    inline int RunReceiver(
        Slipstream::Concurrency::SPSCQueue<TradeMetrics>& trade_metrics_queue,
        const Slipstream::Net::TcpConnection& tcp_connection,
        std::stop_source& stop_src
        )
    {
        using namespace Slipstream::Messages;
        using namespace Slipstream::Codec;
        FrameAccumulator accumulator{};
        Slipstream::Net::LatencyRecorder latency_recorder{};

        while (true) {
            auto receive_result = tcp_connection.Receive(accumulator.GetFreeSpace());
            if (!receive_result.has_value()) {
                print_error(receive_result.error());
                TryShutdownConnection(tcp_connection);
                return EXIT_FAILURE;
            }

            const std::size_t bytes_written = receive_result.value();
            if (bytes_written == 0) {
                stop_src.request_stop();
                PrintLatencyMetrics(latency_recorder);
                return EXIT_SUCCESS;
            }

            accumulator.SetBytesWritten(bytes_written);

            // Extract frames from the accumulator until we get std::nullopt
            while (true) {
                auto get_frame_result = accumulator.GetFrame();
                if (!get_frame_result.has_value()) {
                    auto error = get_frame_result.error();
                    print_error(error);
                    if (error.frame_read_error == FrameReadError::CorruptedBody) {
                        continue;
                    }
                    TryShutdownConnection(tcp_connection);
                    return EXIT_FAILURE;
                }

                auto& frame = get_frame_result.value();
                if (!frame.has_value()) {
                    break;
                }

                std::visit([&stop_src, &trade_metrics_queue, &latency_recorder](const auto& alt) {
                    using TBody = std::remove_cvref_t<decltype(alt)>;
                    if constexpr (std::is_same_v<TBody, NewOrderBody>) {
                        HandleNewOrder(alt,trade_metrics_queue,latency_recorder);
                    } else if constexpr (std::is_same_v<TBody, HeartbeatBody>) {
                        HandleHeartbeat(alt);
                    } else if constexpr (std::is_same_v<TBody, SessionControlBody>) {
                        HandleSessionControl(alt);
                        // Signal Sender to stop on close
                        if (alt.state == SessionState::Close) {
                            stop_src.request_stop();
                        }
                    }
                }, frame.value());

            }

        }
    }

}
