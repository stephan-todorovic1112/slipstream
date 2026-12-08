
#include <chrono>
#include <cstdlib>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <print>
#include <string>
#include <type_traits>
#include <variant>

#include "slipstream/server/l1_book.hpp"
#include "slipstream/server/rolling_vwap.hpp"
#include "slipstream/server/vwap_constants.hpp"
#include "slipstream/server/business_thread.hpp"


namespace Slipstream::Server {

    namespace {
        // Message symbol is not null terminated, so we must compare with
        // strnlen with sizeof(symbol) so no more than 12 bytes are read
        // otherwise strnlen would scan until it finds null-terminator (never if all 12 are used)
        bool IsSymbolMatch(const MarketData& market_event, std::string_view expected) {
            return std::visit([expected](const auto& alt) ->bool {
                return std::string_view{alt.symbol, strnlen(alt.symbol, sizeof(alt.symbol))} == expected;
            }, market_event);
        }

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

    }

    int RunBusinessHandler(Concurrency::SPSCQueue<MarketEvent>& queue,
                            const std::string_view symbol,
                            const std::size_t buffer_capacity,
                            const std::int64_t window_ns)
    {
        L1Book l1_book;
        RollingVwap rolling_vwap{buffer_capacity,window_ns};

        while (true) {

            MarketEvent market_data;
            while (!queue.pop(market_data)) {}

            // Skip it if it's not the ticker we are interested in
            if (!IsSymbolMatch(market_data.event, symbol)) {
                continue;
            }

            if (const bool succeeded  = HandleMarketEvent(market_data, l1_book,rolling_vwap);
                !succeeded) {
                return EXIT_FAILURE;
            }

            TempPrinter(rolling_vwap, market_data.arrived_at_ns);

        }

        return EXIT_SUCCESS;
    }
}
