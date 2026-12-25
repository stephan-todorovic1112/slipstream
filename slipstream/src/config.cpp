#include <CLI/CLI.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <string>

#include "slipstream/server/config.hpp"
#include "slipstream/server/vwap_constants.hpp"
#include "slipstream/codec/fixed_point.hpp"

namespace Slipstream::Server {

    namespace {
        constexpr std::int64_t MaxFixedPointParticipationCap{1'000'000};
        constexpr std::int64_t MaxFixedPointBandBps{1'000'000};

        template <std::size_t DecimalPlaces>
        CLI::Validator FixedPoint() {
            return CLI::Validator([](std::string& input) -> std::string {
                auto result = Codec::ParseFixedPoint<DecimalPlaces>(input);
                if (!result) {
                    return "'" + input + "' is not a valid decimal with at most " + std::to_string(DecimalPlaces) + " decimal places";
                }
                input = std::to_string(result.value());
                return {};
            },
            "DECIMAL[" + std::to_string(DecimalPlaces) + "dp]"
            );
        }

    }

    std::expected<Config, int> ParseCLI(int argc, char* argv[]) {
        CLI::App app{"Slipstream Server"};
        Config cfg;

        const std::map<std::string, Transport> transport_map{
            {"tcp", Transport::Tcp},
        };

        // Strategy Params
        app.add_option("--symbol", cfg.strategy.symbol, "Instrument to trade; messages for other symbols are ignored")->required();
        app.add_option("--max-quantity", cfg.strategy.max_quantity, "Ceiling on any trade")->required()->check(CLI::PositiveNumber);
        app.add_option("--participation-cap", cfg.strategy.participation_cap, "Max fraction of cumulative market volume, in [0,1]")
            ->required()
            ->transform(FixedPoint<Strategy::CapDecimalPlaces>())
            ->check([](const std::string& scaled) -> std::string {
                const auto value = std::stoll(scaled);
                return (value >= 0 && value <= MaxFixedPointParticipationCap) ? "" : "must be in [0, 1]";
                });
        app.add_option("--vwap-window-ms", cfg.strategy.vwap_window_ms, "Trailing rolling window length for the VWAP benchmark (ms)")
            ->required()
            ->check(CLI::Range(1L, Constants::MaxWindowMs));
        app.add_option("--band-bps", cfg.strategy.band_bps, "Required edge in basis points before crossing (1 bp = 0.01%)")
            ->required()
            ->transform(FixedPoint<Strategy::BandDecimalPlaces>())
            ->check([](const std::string& scaled) -> std::string {
                const auto value = std::stoll(scaled);
                return (value >= 0 && value <= MaxFixedPointBandBps) ? "" : "must be in [0, 10,000]";
                });

        // Market Data Endpoint
        app.add_option("--md-host", cfg.md_host, "Market data (quotes) host")->required()->check(CLI::ValidIPV4);
        app.add_option("--md-port", cfg.md_port, "Market data (quotes) port")->required()->check(CLI::Range(1, 65535));

        // Order Entry Endpoint
        app.add_option("--oe-host", cfg.oe_host, "Order entry (trades) host")->required()->check(CLI::ValidIPV4);
        app.add_option("--oe-port", cfg.oe_port, "Order entry (trades) port")->required()->check(CLI::Range(1, 65535));

        app.add_option("--transport", cfg.transport, "Transport (currently only: tcp)")
            ->transform(CLI::CheckedTransformer(transport_map, CLI::ignore_case))
            ->default_str("tcp");

        try {
            app.parse(argc, argv);
        } catch (const CLI::ParseError& e) {
            return std::unexpected{app.exit(e)};
        }

        return cfg;
    }

}
