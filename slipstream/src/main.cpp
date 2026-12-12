
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <future>
#include <functional>
#include <stop_token>
#include <thread>
#include <utility>

#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/messages/gcoe.hpp"
#include "slipstream/net/listener.hpp"
#include "slipstream/server/config.hpp"
#include "slipstream/server/business_thread.hpp"
#include "slipstream/server/market_event.hpp"
#include "slipstream/server/network_thread.hpp"
#include "slipstream/server/vwap_constants.hpp"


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

    // Initialize SPSC Queues for Market Events (Network -> Business)
    // and for New Orders (Business -> Network)
    auto market_event_spsc = Slipstream::Concurrency::SPSCQueue<Slipstream::Server::MarketEvent>{};
    auto order_spsc = Slipstream::Concurrency::SPSCQueue<Slipstream::Messages::NewOrderBody>{};

    // Create a stop_source for clean exiting on either client shutdown
    // and atomic<bool> for when MD_Client exits and all orders have been pushed to order_spsc
    // and atomic<bool> so the business thread can know if the network thread (consumer) is still alive
    // to handle full order_spsc case (whether to wait or exit)
    std::stop_source stop_source{};
    std::atomic business_alive{true};
    std::atomic network_alive{true};

    // Pass them to the network_thread

    std::packaged_task network_handler(Slipstream::Server::RunNetworkHandler);
    std::future<int> network_handler_future = network_handler.get_future();

    std::jthread network_thread{
        std::move(network_handler),
        stop_source,
        std::cref(md_client_listener),
        std::cref(oe_client_listener),
        std::ref(market_event_spsc),
        std::ref(order_spsc),
        std::ref(business_alive),
        std::ref(network_alive)
    };

    // Business Thread

    const std::size_t buffer_capacity = Slipstream::Server::Constants::CalculateBufferCapacity(cfg.strategy.vwap_window_ms);
    const std::int64_t window_ns = Slipstream::Server::Constants::CalculateWindowNs(cfg.strategy.vwap_window_ms);

    std::packaged_task business_handler(Slipstream::Server::RunBusinessHandler);
    std::future<int> business_handler_future = business_handler.get_future();

    std::jthread business_thread{
        std::move(business_handler),
        stop_source,
        std::ref(market_event_spsc),
        std::ref(order_spsc),
        cfg.strategy.symbol,
        buffer_capacity,
        window_ns,
        std::ref(business_alive),
        std::ref(network_alive)
    };

    const int NETWORK_HANDLER_RESULT = network_handler_future.get();
    const int BUSINESS_HANDLER_RESULT = business_handler_future.get();
    return NETWORK_HANDLER_RESULT | BUSINESS_HANDLER_RESULT;
}
