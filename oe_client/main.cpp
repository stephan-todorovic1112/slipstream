#include <CLI/CLI.hpp>

#include <cstdint>
#include <filesystem>
#include <future>
#include <stop_token>
#include <string>
#include <thread>

#include "oe_client.hpp"
#include "trade_metrics.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"

int main(int argc, char* argv[]) {

    CLI::App app{"Order Entry Client Application"};

    std::string host;
    std::uint16_t port{};
    std::filesystem::path csv_path;
    std::uint64_t speed{};

    app.add_option("--host", host, "Host IP address")->required();
    app.add_option("--port", port, "Port number")->required()->check(CLI::Range(1, 65535));
    app.add_option("--csv_path", csv_path, "Path to CSV data file")->required()->check(CLI::ExistingFile);
    app.add_option("--speed", speed, "Speed at which to run application")->default_val(1)->check(CLI::PositiveNumber);


    CLI11_PARSE(app, argc, argv);

    auto parser_init_result = OEClient::InitializeParser(csv_path);
    if (!parser_init_result.has_value()) {
        return parser_init_result.error();
    }

    const auto tcp_connection_init_result = OEClient::InitializeTcpConnection(host,port);
    if (!tcp_connection_init_result.has_value()) {
        return tcp_connection_init_result.error();
    }

    auto& csv_parser = parser_init_result.value();
    const auto& tcp_connection = tcp_connection_init_result.value();
    Slipstream::Concurrency::SPSCQueue<OEClient::TradeMetrics> trade_metrics_queue{};

    std::stop_source stop_src{};

    // Sender Thread
    std::packaged_task sender_task(OEClient::RunSender);
    std::future<int> sender_result = sender_task.get_future();

    std::jthread sender{
        std::move(sender_task),
        std::ref(trade_metrics_queue),
        std::cref(tcp_connection),
        std::ref(csv_parser),
        stop_src.get_token(),
        speed
    };

    // Receiver Thread
    std::packaged_task receiver_task(OEClient::RunReceiver);
    std::future<int> receiver_result = receiver_task.get_future();

    std::jthread receiver{
        std::move(receiver_task),
        std::ref(trade_metrics_queue),
        std::ref(tcp_connection),
        std::ref(stop_src)
    };

    const int OE_CLIENT_RESULT = (sender_result.get() | receiver_result.get());

    return OE_CLIENT_RESULT;
}
