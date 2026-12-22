
#include <cstdlib>
#include <functional>
#include <future>
#include <thread>
#include <utility>

#include "slipstream/net/listener.hpp"
#include "slipstream/server/business_thread.hpp"
#include "slipstream/server/config.hpp"
#include "slipstream/server/network_thread.hpp"
#include "slipstream/server/session_stats.hpp"
#include "slipstream/server/thread_channels.hpp"
#include "slipstream/server/execution_report.hpp"
#include "slipstream/server/latency_recorder.hpp"

int main(int argc, char* argv[]) {
    auto parse_cfg_result = Slipstream::Server::ParseCLI(argc, argv);
    if (!parse_cfg_result) {
        return parse_cfg_result.error();
    }

    const auto& cfg = parse_cfg_result.value();

    // Initialize Both Listeners

    auto md_client_listener_init_result = Slipstream::Server::InitializeListener(cfg.md_host.c_str(), cfg.md_port);
    if (!md_client_listener_init_result.has_value()) {
        return EXIT_FAILURE;
    }

    const auto md_client_listener = std::move(md_client_listener_init_result.value());

    auto oe_client_listener_init_result = Slipstream::Server::InitializeListener(cfg.oe_host.c_str(), cfg.oe_port);
    if (!oe_client_listener_init_result.has_value()) {
        return EXIT_FAILURE;
    }

    const auto oe_client_listener = std::move(oe_client_listener_init_result.value());

    // Initialize shared data
    Slipstream::Server::ThreadChannels thread_channels{};
    Slipstream::Server::LatencyRecorder latency_recorder{};

    // Network Thread

    std::packaged_task network_handler(Slipstream::Server::RunNetworkHandler);
    std::future<int> network_handler_future = network_handler.get_future();

    std::jthread network_thread{
        std::move(network_handler),
        std::cref(md_client_listener),
        std::cref(oe_client_listener),
        std::ref(thread_channels),
        std::ref(latency_recorder)
    };

    // Business Thread
    Slipstream::Server::SessionStats session_stats{};

    std::packaged_task business_handler(Slipstream::Server::RunBusinessHandler);
    std::future<int> business_handler_future = business_handler.get_future();

    std::jthread business_thread{
        std::move(business_handler),
        std::ref(thread_channels),
        std::cref(cfg.strategy),
        std::ref(session_stats)
    };

    const int NETWORK_HANDLER_RESULT = network_handler_future.get();
    const int BUSINESS_HANDLER_RESULT = business_handler_future.get();

    auto percentile_data = latency_recorder.Percentiles();
    Slipstream::Server::PrintExecutionReport(cfg.strategy, session_stats, percentile_data);
    return NETWORK_HANDLER_RESULT | BUSINESS_HANDLER_RESULT;
}
