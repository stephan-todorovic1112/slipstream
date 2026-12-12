#include <CLI/CLI.hpp>

#include <atomic>
#include <cstdint>
#include <future>
#include <map>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>

#include "slipstream/codec/fixed_point.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/messages/gcoe.hpp"
#include "slipstream/net/listener.hpp"
#include "slipstream/server/business_thread.hpp"
#include "slipstream/server/market_event.hpp"
#include "slipstream/server/network_thread.hpp"
#include "slipstream/server/vwap_constants.hpp"

namespace {
    enum class Transport { Tcp };

    const std::map<std::string, Transport> transport_map{
        {"tcp", Transport::Tcp},
    };

    struct Config {
        std::string symbol;
        std::int64_t max_quantity{};
        std::int64_t participation_cap{};
        std::int64_t vwap_window_ms{};
        std::int64_t band_bps{};
        std::string md_host;
        std::uint16_t md_port{};
        std::string oe_host;
        std::uint16_t oe_port{};
        Transport transport{Transport::Tcp};
    };

    template <std::size_t DecimalPlaces>
    CLI::Validator FixedPoint() {
        return CLI::Validator([](std::string& input) -> std::string {
            auto result = Slipstream::Codec::ParseFixedPoint<DecimalPlaces>(input);
            if (!result) {
                return "'" + input + "' is not a valid decimal with at most " + std::to_string(DecimalPlaces) + " decimal places";
            }
            input = std::to_string(result.value());
            return {};
        },
        "DECIMAL[" + std::to_string(DecimalPlaces) + "dp]"
        );
    }
}  // namespace

int main(int argc, char* argv[]) {
    CLI::App app{"Slipstream Server"};
    Config cfg;

    // Strategy Params
    app.add_option("--symbol", cfg.symbol, "Instrument to trade; messages for other symbols are ignored")->required();
    app.add_option("--max-quantity", cfg.max_quantity, "Ceiling on any trade")->required()->check(CLI::PositiveNumber);
    app.add_option("--participation-cap", cfg.participation_cap, "Max fraction of cumulative market volume, in [0,1]")
        ->required()
        ->transform(FixedPoint<6>())
        ->check([](const std::string& scaled) -> std::string {
            const auto value = std::stoll(scaled);
            return (value >= 0 && value <= 1'000'000) ? "" : "must be in [0, 1]";
            });
    app.add_option("--vwap-window-ms", cfg.vwap_window_ms, "Trailing rolling window length for the VWAP benchmark (ms)")
        ->required()
        ->check(CLI::Range(1L, Slipstream::Server::Constants::MaxWindowMs));
    app.add_option("--band-bps", cfg.band_bps, "Required edge in basis points before crossing (1 bp = 0.01%)")
        ->required()
        ->transform(FixedPoint<2>())
        ->check(CLI::NonNegativeNumber);

    // Market Data Endpoint
    app.add_option("--md-host", cfg.md_host, "Market data (quotes) host")->required()->check(CLI::ValidIPV4);
    app.add_option("--md-port", cfg.md_port, "Market data (quotes) port")->required()->check(CLI::Range(1, 65535));

    // Order Entry Endpoint
    app.add_option("--oe-host", cfg.oe_host, "Order entry (trades) host")->required()->check(CLI::ValidIPV4);
    app.add_option("--oe-port", cfg.oe_port, "Order entry (trades) port")->required()->check(CLI::Range(1, 65535));

    app.add_option("--transport", cfg.transport, "Transport (currently only: tcp)")
        ->transform(CLI::CheckedTransformer(transport_map, CLI::ignore_case))
        ->default_str("tcp");

    CLI11_PARSE(app, argc, argv);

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

    const std::size_t buffer_capacity = Slipstream::Server::Constants::CalculateBufferCapacity(cfg.vwap_window_ms);
    const std::int64_t window_ns = Slipstream::Server::Constants::CalculateWindowNs(cfg.vwap_window_ms);

    std::packaged_task business_handler(Slipstream::Server::RunBusinessHandler);
    std::future<int> business_handler_future = business_handler.get_future();

    std::jthread business_thread{
        std::move(business_handler),
        stop_source,
        std::ref(market_event_spsc),
        std::ref(order_spsc),
        cfg.symbol,
        buffer_capacity,
        window_ns,
        std::ref(business_alive),
        std::ref(network_alive)
    };

    const int NETWORK_HANDLER_RESULT = network_handler_future.get();
    const int BUSINESS_HANDLER_RESULT = business_handler_future.get();
    return NETWORK_HANDLER_RESULT | BUSINESS_HANDLER_RESULT;
}
