
#include <chrono>
#include <cstdlib>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <print>
#include <stop_token>
#include <string>
#include <type_traits>
#include <variant>

#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/server/market_event.hpp"
#include "slipstream/server/l1_book.hpp"
#include "slipstream/server/rolling_vwap.hpp"
#include "slipstream/server/vwap_constants.hpp"
#include "slipstream/server/business_thread.hpp"


namespace Slipstream::Server {

    namespace {

        // Bid / Ask price and quantity must be > 0 and <= Max
        [[nodiscard]] bool IsQuoteValid(const Messages::QuoteBody quote) {
            return quote.bid_px > 0 && quote.ask_px > 0
                    && quote.bid_px <= Constants::MaxPrice && quote.ask_px <= Constants::MaxPrice
                    && quote.bid_qty > 0 && quote.ask_qty > 0
                    && quote.bid_qty <= Constants::MaxQuantity && quote.ask_qty <= Constants::MaxQuantity;
        }

        [[nodiscard]] bool HandleMarketEvent(
            const MarketEvent& event_data,
            L1Book& l1_book,
            RollingVwap& rolling_vwap)
        {
            return std::visit([&](const auto& alt) -> bool  {
                using TEvent = std::remove_cvref_t<decltype(alt)>;
                if constexpr (std::is_same_v<TEvent, Messages::QuoteBody>) {
                    if (IsQuoteValid(alt)) {
                        l1_book.Update(alt);
                        auto insert_result = rolling_vwap.Insert(alt,event_data.arrived_at_ns);
                        return insert_result;
                    }
                    // Invalid Quote dropped
                    return true;

                } else {
                    return true;
                }

                return false;
            }, event_data.event);
        }

        void TempPrinter(RollingVwap& rolling_vwap , std::int64_t arrival_time) {
            if (const auto& vwap = rolling_vwap.GetVwap(arrival_time); vwap.has_value()) {
                std::println("Time {} : VWAP {}", arrival_time, vwap.value());
            } else {
                std::println("Time {} : VWAP: N/A", arrival_time);
            }
        }

        enum class ProcessMarketDateOutcome : std::uint8_t {\
            Processed = 1,
            Empty = 2,
            Failed = 3,
        };

        [[nodiscard]] ProcessMarketDateOutcome ProcessMarketData(
            Concurrency::SPSCQueue<MarketEvent>& queue,
            RollingVwap& rolling_vwap,
            L1Book& l1_book,
            const std::string_view symbol)
        {
            using enum ProcessMarketDateOutcome;

            MarketEvent market_data;
            if (!queue.pop(market_data)) {
                return Empty;
            }

            // Skip it if it's not the ticker we are interested in
            if (!IsSymbolMatch(market_data.event, symbol)) {
                return Processed;
            }

            if (const bool succeeded  = HandleMarketEvent(market_data, l1_book,rolling_vwap); !succeeded) {
                return Failed; // Failure
            }

            TempPrinter(rolling_vwap, market_data.arrived_at_ns);
            return Processed;
        }

    }

    int RunBusinessHandler(
        std::stop_source stop_source,
        Concurrency::SPSCQueue<MarketEvent>& queue,
        const std::string_view symbol,
        const std::size_t buffer_capacity,
        const std::int64_t window_ns)
    {
        using enum ProcessMarketDateOutcome;

        L1Book l1_book;
        RollingVwap rolling_vwap{buffer_capacity,window_ns};

        while (true) {

            // Check if a stop was requested first, then drain the queue (if we check after new items may have been pushed)
            if (stop_source.stop_requested()) {

                while (true) {

                    // Keep going until Queue is Empty or Fails
                    switch (ProcessMarketData(queue, rolling_vwap, l1_book,symbol)) {
                        case Processed:
                            break;
                        case Empty:
                            return EXIT_SUCCESS;
                        case Failed:
                            stop_source.request_stop();
                            return EXIT_FAILURE;
                    }
                }
                break;
            }

            if (const auto outcome = ProcessMarketData(queue, rolling_vwap, l1_book,symbol); outcome == Failed) {
                stop_source.request_stop();
                return EXIT_FAILURE;
            }

        }

        return EXIT_SUCCESS;
    }
}
