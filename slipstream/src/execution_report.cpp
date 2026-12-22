
#include "slipstream/server/execution_report.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>
#include <optional>
#include <print>
#include <string>

#include "slipstream/codec/fixed_point.hpp"
#include "slipstream/server/latency_recorder.hpp"
#include "slipstream/server/session_stats.hpp"
#include "slipstream/server/strategy.hpp"
#include "slipstream/server/latency_recorder.hpp"

namespace Slipstream::Server {

    namespace {
        constexpr std::size_t PriceDecimalPlaces = 4;
        constexpr std::size_t PercentDecimalPlaces = 2;
        constexpr std::size_t BpsDecimalPlaces = 2;
        constexpr int PrintWidth = 20;
        constexpr int PercentScaleFactor = 10'000;
        constexpr int SlippageScaleFactor = 1'000'000; // (10^4 for BPS * 10^2 for 2 decimal places = 10^6)
        constexpr std::int64_t MinValidExcessNotional = std::numeric_limits<std::int64_t>::min() / SlippageScaleFactor;
        constexpr std::int64_t MaxValidExcessNotional = std::numeric_limits<std::int64_t>::max() / SlippageScaleFactor;
        constexpr std::int64_t PpmToPercentAtTwoDecimalPlaces = 100;
        constexpr std::int64_t NsToUsConversionFactor = 100;
        constexpr std::int64_t PercentileDecimalPlaces = 1;

        std::optional<std::int64_t> CalculateSessionVwap(const SessionStats& session_stats) {
            if (session_stats.market_qty == 0) {
                return std::nullopt;
            }

            return  DivideRoundHalfAway(session_stats.quote_notional ,session_stats.market_qty);
        }

        std::string FormatAvgFillPrice(const SessionStats& session_stats, const std::int64_t executed_qty) {

            const auto notional_sum = AddWithOverflowCheck(session_stats.buy_notional, session_stats.sell_notional);

            if (!notional_sum.has_value() || executed_qty == 0) {
                return "N/A";
            }

            const std::int64_t avg_fill_px = DivideRoundHalfAway(notional_sum.value(), executed_qty);
            return FormatFixedPoint(avg_fill_px, PriceDecimalPlaces);
        }

        std::string FormatExecutedQtyPercentage(const SessionStats& session_stats, const std::int64_t executed_qty) {

            if (session_stats.market_qty == 0) {
                return "N/A";
            }
            const std::int64_t executed_qty_percentage = DivideRoundHalfAway(executed_qty * PercentScaleFactor, session_stats.market_qty);
            return FormatFixedPoint(executed_qty_percentage, PercentDecimalPlaces);
        }

        std::string FormatSessionVwap(const std::optional<std::int64_t> session_vwap) {

            if (!session_vwap.has_value()) {
                return "N/A";
            }

            return FormatFixedPoint(session_vwap.value(), PriceDecimalPlaces);
        }

        std::string FormatSlippage(const SessionStats& session_stats, const std::int64_t executed_qty,  const std::optional<std::int64_t> maybe_session_vwap) {

            if (executed_qty == 0 || !maybe_session_vwap.has_value() || maybe_session_vwap.value() == 0) {
                return "N/A";
            }

            const std::int64_t session_vwap = maybe_session_vwap.value();

            // Excess Notional = (buy_notional - V * buy_qty) - (sell_notional - V * sell_qty)
            const std::int64_t excess_notional = (session_stats.buy_notional - (session_vwap * session_stats.buy_qty))
                - (session_stats.sell_notional - (session_vwap * session_stats.sell_qty));

            // Larger than 0 -> bought above / sold below VWAP -> (adverse)
            // Less than 0   -> bought below / sold above VWAP -> (favorable)
            const std::string slippage_label = (excess_notional < 0) ? "(favorable)" : "(adverse)";

            // UB if excess_notional * scale factor > INT64_MAX || < INT64_MIN
            if (excess_notional < MinValidExcessNotional || excess_notional > MaxValidExcessNotional) {
                return "N/A";
            }

            // slippage = excess_notional / (executed_qty * V) * ScaleFactor (with rounding to avoid truncation)
            const std::int64_t slippage = DivideRoundHalfAway(excess_notional * SlippageScaleFactor, executed_qty * session_vwap);

            return FormatFixedPoint(slippage, BpsDecimalPlaces) + " bps " + slippage_label;
        }

        std::string FormatParticipation(const SessionStats& session_stats, const Strategy& strategy) {
            if (session_stats.window_quoted_qty == 0) {
                return "N/A";
            }

            const std::int64_t participation = DivideRoundHalfAway(session_stats.window_traded_qty * PercentScaleFactor, session_stats.window_quoted_qty);
            const std::int64_t cap_percentage = DivideRoundHalfAway(strategy.participation_cap , PpmToPercentAtTwoDecimalPlaces);

            return FormatFixedPoint(participation, PercentDecimalPlaces) + "% "
            + std::format("(cap {}%)", FormatFixedPoint(cap_percentage, PercentDecimalPlaces));
        }

        struct FormatedLatencyNumbers {
            std::string p50_us;
            std::string p99_us;
            std::string p999_us;
            std::string sample_size;
            std::string dropped_count;
        };

        FormatedLatencyNumbers FormatLatencyNumbers(const std::optional<LatencyRecorder::PercentileData>& percentile_data) {
            if (!percentile_data.has_value()) {
                return {
                    .p50_us= "N/A",
                    .p99_us="N/A",
                    .p999_us="N/A",
                    .sample_size = "0",
                    .dropped_count = "0",
                };
            }

            const LatencyRecorder::PercentileData& data = percentile_data.value();

            auto to_us = [](std::int64_t percentile_ns) {
                return DivideRoundHalfAway(percentile_ns, NsToUsConversionFactor);
            };

            return {
                .p50_us= FormatFixedPoint(to_us(data.p50),PercentileDecimalPlaces) + " us",
                .p99_us= FormatFixedPoint(to_us(data.p99),PercentileDecimalPlaces) + " us",
                .p999_us = FormatFixedPoint(to_us(data.p999),PercentileDecimalPlaces) + " us",
                .sample_size = std::to_string(data.sample_size),
                .dropped_count = std::to_string(data.dropped_count),
            };

        }
    }

    std::string FormatFixedPoint(std::int64_t fixed_point, std::size_t decimal_places) {

        assert(fixed_point > std::numeric_limits<std::int64_t>::min()); // UB if we negate INT64_MIN

        const std::string sign = fixed_point < 0 ? "-" : "";
        const std::int64_t remaining{std::abs(fixed_point)};

        if (decimal_places == 0) {
            return sign + std::to_string(remaining);
        }

        // Codec::Pow overflows past this limit
        assert(decimal_places <= 18);
        const std::int64_t divisor = Codec::Pow(10, decimal_places);
        const std::int64_t whole = remaining / divisor;
        const std::int64_t fractional = remaining % divisor;

        return std::format("{}{}.{:0{}}", sign, whole, fractional, decimal_places);

    }


    void PrintExecutionReport(
        const Strategy& strategy,
        const SessionStats& session_stats,
        const std::optional<LatencyRecorder::PercentileData>& percentile_data
        )
    {

        const std::optional<std::int64_t> session_vwap = CalculateSessionVwap(session_stats);
        const std::int64_t executed_qty = session_stats.buy_qty + session_stats.sell_qty;

        const std::string executed_percentage_str = FormatExecutedQtyPercentage(session_stats, executed_qty);
        const std::string avg_fill_px_str = FormatAvgFillPrice(session_stats, executed_qty);
        const std::string session_vwap_str = FormatSessionVwap(session_vwap);
        const std::string slippage_str = FormatSlippage(session_stats, executed_qty, session_vwap);
        const std::string participation_str = FormatParticipation(session_stats, strategy);
        const FormatedLatencyNumbers formatted_latency_numbers = FormatLatencyNumbers(percentile_data);

        std::println("=== SLIPSTREAM EXECUTION REPORT ===");
        std::println("{:<{}}{}", "symbol", PrintWidth, strategy.symbol);
        std::println("{:<{}}{}", "market qty", PrintWidth, session_stats.market_qty);
        std::println("{:<{}}{:<8}({}%)", "executed qty", PrintWidth, executed_qty, executed_percentage_str);
        std::println("{:<{}}{}", "avg fill price", PrintWidth, avg_fill_px_str);
        std::println("{:<{}}{}", "session VWAP", PrintWidth, session_vwap_str);
        std::println("{:<{}}{}", "slippage vs VWAP", PrintWidth, slippage_str);
        std::println("{:<{}}{}", "participation", PrintWidth, participation_str);
        std::println("{:<{}}{}", "halted trade count", PrintWidth, session_stats.halted_trade_counter);
        std::println("{:<{}}{}", "tick-to-order p50", PrintWidth, formatted_latency_numbers.p50_us);
        std::println("{:<{}}{}", "tick-to-order p99", PrintWidth, formatted_latency_numbers.p99_us);
        std::println("{:<{}}{}", "tick-to-order p99.9", PrintWidth, formatted_latency_numbers.p999_us);
        std::println("{:<{}}{}", "latency samples", PrintWidth, formatted_latency_numbers.sample_size);
        std::println("{:<{}}{}", "latency dropped", PrintWidth, formatted_latency_numbers.dropped_count);
    }

}
